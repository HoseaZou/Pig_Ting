#pragma once
#include "M5Unified.h"

// Keys are persisted only under simulator/data, never on the physical ESP32.
class Preferences {
    std::filesystem::path directory_;
    static std::string checked(const char* value) {
        std::string s(value);
        if (s.empty() || s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=s.npos)
            throw std::runtime_error("Invalid preference key");
        return s;
    }
    std::filesystem::path path(const char* key) const { return directory_/(checked(key)+".bin"); }
    template<class T> T get(const char* key,T fallback) const {
        T result{};
        return getBytesLength(key)==sizeof(T) && getBytes(key,&result,sizeof(T))==sizeof(T) ? result : fallback;
    }
public:
    // Simulator-only probe: mimic an ESP Preferences write returning zero.
    std::string watchedUIntKey;
    unsigned watchedUIntWrites=0,failWatchedUIntWrites=0;
    std::string failNextBlobKey;
    bool begin(const char* name,bool=false) {
        directory_=sim::dataRoot/checked(name);
        std::filesystem::create_directories(directory_); return true;
    }
    bool isKey(const char* key) const { return std::filesystem::exists(path(key)); }
    size_t getBytesLength(const char* key) const {
        std::error_code ec; auto n=std::filesystem::file_size(path(key),ec); return ec ? 0 : static_cast<size_t>(n);
    }
    size_t getBytes(const char* key,void* out,size_t n) const {
        std::ifstream f(path(key),std::ios::binary);
        if (!f) return 0;
        f.read(static_cast<char*>(out),n); return static_cast<size_t>(f.gcount());
    }
    size_t putBytes(const char* key,const void* data,size_t n) {
        if(failNextBlobKey==key) {failNextBlobKey.clear();return 0;}
        auto dest=path(key), temp=dest; temp+=L".tmp";
        { std::ofstream f(temp,std::ios::binary|std::ios::trunc);
          f.write(static_cast<const char*>(data),n); f.flush();
          if(!f) throw std::runtime_error("Unable to save simulator preferences"); }
        if(!MoveFileExW(temp.c_str(),dest.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
            throw std::runtime_error("Unable to commit simulator preferences");
        return n;
    }
    bool getBool(const char* k,bool d=false) const { return get<bool>(k,d); }
    uint16_t getUShort(const char* k,uint16_t d=0) const { return get<uint16_t>(k,d); }
    uint32_t getUInt(const char* k,uint32_t d=0) const { return get<uint32_t>(k,d); }
    size_t putBool(const char* k,bool v) { return putBytes(k,&v,sizeof(v)); }
    size_t putUShort(const char* k,uint16_t v) { return putBytes(k,&v,sizeof(v)); }
    size_t putUInt(const char* k,uint32_t v) {
        if(watchedUIntKey==k) {
            ++watchedUIntWrites;
            if(failWatchedUIntWrites) {--failWatchedUIntWrites;return 0;}
        }
        return putBytes(k,&v,sizeof(v));
    }
};
