// fnxf_xiii_2 (2026-10-25, fnxf_xiii_2_switch_buttons): the game's button pictures as the Switch's (fnxf_xiii_2_switch_buttons.cpp).
#pragma once

#include <cstdint>

namespace fnxf_xiii_2 {

bool SwitchButtonsActive();
// Once the config is loaded (FnxfXiii2App::OnPreSetup), before the game's files are read: the controller picture
// (tex/controller.png and .ini in the NRO's romfs, when there).
void SwitchButtonsInit();
// render/textures.cpp Upload, before a one-level texture's data is read (Renut's format, GpuTextureFormat).
// fnxf_xiii_2 (2026-11-18, fnxf_xiii_2_switch_live_trigger): the Live Trigger choice's buttons in the Switch's places
// (fnxf_xiii_2_live_trigger_layout.cpp); called by SwitchButtonsInit.
void LiveTriggerLayoutInit();
void IndirectCensusInit();  // fnxf_xiii_2_indirect_census.cpp
// fnxf_xiii_2 (2026-11-20, fnxf_xiii_2_switch_cinematic): the Cinematic Action buttons (fnxf_xiii_2_cinematic_buttons.cpp);
// Init called by SwitchButtonsInit, Patch by SwitchButtonsPatch.
void CinematicButtonsInit();
void CinematicButtonsPatch(uint8_t *data, uint32_t format, uint32_t width, uint32_t height, bool tiled);
bool SwitchButtonsDarkTheme();  // the console's theme is basic black (read once)
uint32_t SwitchButtonsTiledOffset(uint32_t x, uint32_t y, uint32_t width, uint32_t lb);  // the 360's tiling, in units
void SwitchButtonsPatch(uint8_t *data, uint32_t format, uint32_t width, uint32_t height, bool tiled);

}  // namespace fnxf_xiii_2
