#pragma once
// Seven segments are drawn directly into the existing RGB565 home framebuffer.
void drawHomeClock() {
    uint32_t date=rtcDateKey(), minutes=clockSecondOfDay/60;
    canvas.fillRoundRect(6,56,82,53,6,0x7BCA);
    canvas.fillRoundRect(9,59,76,47,4,0x2166);
    static const uint8_t digit[]={63,6,91,79,102,109,125,7,127,111};
    const int value[]={int(minutes/600),int(minutes/60%10),int(minutes%60/10),int(minutes%10)};
    const int offsets[]={14,29,51,66};
    for(int i=0;i<4;++i) {
        uint8_t mask=date?digit[value[i]]:64;
        const int parts[][4]={{2,0,8,2},{10,2,2,7},{10,11,2,7},{2,18,8,2},{0,11,2,7},{0,2,2,7},{2,9,8,2}};
        for(int k=0;k<7;++k) canvas.fillRect(offsets[i]+parts[k][0],64+parts[k][1],parts[k][2],parts[k][3],mask&(1<<k)?0xCFF4:0x3248);
    }
    canvas.fillRect(45,69,2,2,0xCFF4);canvas.fillRect(45,77,2,2,0xCFF4);
    canvas.setTextColor(0xBEB2);canvas.setCursor(26,87);
    if(date) canvas.printf("%02u/%02u",(unsigned)(date/100%100),(unsigned)(date%100));
    else canvas.print("待校时");
}
