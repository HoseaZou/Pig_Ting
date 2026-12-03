// Maintenance sketch: back up NVS first, then restore normal firmware afterward.
// Erases only the current game's pig_ting namespace, not system calibration.
#include <Arduino.h>
#include <nvs.h>

bool attempted=false;
void setup() {
    Serial.begin(115200);
    Serial.setTimeout(250);
    delay(400);
    Serial.println("FACTORY_RESET_READY: send RESET_ALL_PIG_TING");
}
void loop() {
    if(!Serial.available()) { delay(10); return; }
    String command=Serial.readStringUntil('\n'); command.trim();
    if(command!="RESET_ALL_PIG_TING" || attempted) return;
    attempted=true;
    nvs_handle_t handle;
    esp_err_t result=nvs_open("pig_ting",NVS_READWRITE,&handle);
    if(result!=ESP_OK) { Serial.printf("FACTORY_RESET_FAIL open=%d\n",result); return; }
    result=nvs_erase_all(handle);
    if(result==ESP_OK) result=nvs_commit(handle);
    nvs_close(handle);
    if(result!=ESP_OK) { Serial.printf("FACTORY_RESET_FAIL erase/commit=%d\n",result); return; }
    result=nvs_open("pig_ting",NVS_READONLY,&handle);
    if(result!=ESP_OK) { Serial.printf("FACTORY_RESET_FAIL reopen=%d\n",result); return; }
    size_t remaining=999;
    result=nvs_get_used_entry_count(handle,&remaining);
    nvs_close(handle);
    if(result!=ESP_OK || remaining!=0) {
        Serial.printf("FACTORY_RESET_FAIL verify=%d entries=%u\n",result,(unsigned)remaining);
        return;
    }
    Serial.println("FACTORY_RESET_OK namespace=pig_ting remaining_entries=0");
}
