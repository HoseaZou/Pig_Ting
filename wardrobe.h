#pragma once
#include "custom_assets.h"

// Persist stable IDs instead of list indices, so reordering custom items is safe.
uint16_t equippedCostumes[3] = {0,0,0};
uint16_t draftCostumes[3] = {0,0,0};
bool costumePreview = false;
const CostumeItem* findCostume(uint16_t id, uint8_t slot) {
    for (size_t i=0;i<COSTUME_COUNT;i++)
        if (COSTUMES[i].id==id && COSTUMES[i].slot==slot) return &COSTUMES[i];
    return nullptr;
}
void drawCostume(M5Canvas& c,int cx,int cy,uint8_t slot) {
    const auto* item=findCostume(costumePreview ? draftCostumes[slot] : equippedCostumes[slot],slot);
    if (!item) return;
    for (uint16_t i=0;i<item->count;i++) {
        const auto& p=item->pixels[i];
        c.fillRect(cx+p.x*4,cy+p.y*4,p.w*4,p.h*4,p.color);
    }
}
