// Maintenance-only sketch. Flash the normal game again after using this tool.
// Compile with the project root on the include path; never erase NVS.
#include <Arduino.h>
#include <Preferences.h>
#include <stddef.h>
#include <game_data.h>

static_assert(sizeof(PetState)==60, "Unexpected ESP32 save layout");
static_assert(offsetof(PetState, exp)==0 && offsetof(PetState, level)==4,
              "Unexpected growth field offsets");
bool attempted=false;

void setup() {
    Serial.begin(115200);
    Serial.setTimeout(250);
    delay(400);
    Serial.println("RESET_TOOL_READY: send RESET_LEVEL to reset only level/exp");
}

void loop() {
    if(!Serial.available()) { delay(10); return; }
    String command=Serial.readStringUntil('\n'); command.trim();
    if(command!="RESET_LEVEL" || attempted) return;
    attempted=true;
    Preferences storage;
    if(!storage.begin("pig_ting",false)) { Serial.println("RESET_FAIL: open"); return; }
    PetState before{}, after{}, verified{};
    if(storage.getBytesLength("pet_save")!=sizeof(before) ||
       storage.getBytes("pet_save",&before,sizeof(before))!=sizeof(before)) {
        Serial.println("RESET_FAIL: save missing or layout mismatch"); storage.end(); return;
    }
    if(before.level<1 || before.level>MAX_LEVEL || before.exp<0) {
        Serial.println("RESET_FAIL: invalid growth fields"); storage.end(); return;
    }
    memcpy(&after,&before,sizeof(after));
    after.level=1; after.exp=0;
    Serial.printf("RESET_BEFORE level=%d exp=%d\n",before.level,before.exp);
    if(storage.putBytes("pet_save",&after,sizeof(after))!=sizeof(after) ||
       storage.getBytes("pet_save",&verified,sizeof(verified))!=sizeof(verified) ||
       memcmp(&after,&verified,sizeof(after))!=0) {
        Serial.println("RESET_FAIL: write/readback"); storage.end(); return;
    }
    Serial.println("RESET_OK level=1 exp=0; all other pet bytes preserved");
    Serial.println("RESET_OK no study, wardrobe, achievements or settings keys written");
    storage.end();
}
