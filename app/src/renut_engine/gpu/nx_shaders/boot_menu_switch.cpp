// fnxf_xiii_2 (2026-10-25): boot_menu_switch.h.
//
// The menu draws on the shader pre-pass's screen (prepass_screen.h: the game's dashboard art and the system font)
// through libnx's framebuffer on the default window, which is free until the renderer makes its swapchain. One page:
//   Language       English, Deutsch, Français, Español, Italiano (each in its own language): user_language, the
//                  Xbox 360 language the game reads (XGetLanguage and XConfig: 1, 3, 4, 5, 6); the game has the
//                  text of all five (txtres_us / _gr / _fr / _sp / _it).
//   Frame interval 1-4 refreshes a frame: fnxf_xiii_2_frame_interval (frame_interval.h; the game's own 30 fps lock off,
//                  except for prerendered movies).
//   Resolution     1024x576 (the game's) or 1280x720 (fnxf_xiii_2_render_720p, experimental). At 1280x720 nothing is
//                  upscaled: the upscaler is Off and cannot be changed.
//   Anti-aliasing  Off, MSAA 2x (the game's own), 4x or 8x: fnxf_xiii_2_diag_msaa_off, fnxf_xiii_2_msaa_samples (2026-11-06:
//                  the game's 2x targets made with 4 or 8 samples on the host, render/surfaces.cpp). (SMAA was an option on 2026-10-25 and
//                  was removed the same day: it looked worse than the game's MSAA. A settings file's "smaa" reads as
//                  MSAA 2x.) fnxf_xiii_2 (2026-11-07): or FSR 3.1 (fnxf_xiii_2_fsr3, render/fsr3.cpp: MSAA off, the scene's
//                  motion vectors): temporal anti-aliasing at 1280x720, and the upscale too at 1024x576, where the
//                  Upscaler row then shows FSR 3.1 and cannot be changed.
//   Upscaler       Lanczos (fnxf_xiii_2_renut_upscale_filter 1) or FSR 1 (3) where the picture is enlarged, bilinear (4)
//                  where it is reduced or kept (2026-11-08: Bilinear is no longer a choice of its own).
//                  At 1280x720 the upscale draw is 1:1: the row shows Off (bilinear does the copy).
// fnxf_xiii_2 (2026-11-07): the main page is Language, Handheld settings, Docked settings, Achievements, Reset, Start (since
// 2026-12-02 with Shared graphics settings after Docked settings, see below); the
// rows above (Frame interval to Upscaler) are on each mode's page, Resolution also 1600x900 and 1920x1080
// (fnxf_xiii_2_render_height). Docked on a 1080p TV the output is 1920x1080 (render/graphics_options.cpp), except with a
// 1280x720 scene. The page of the mode the console starts
// the game in (Reverse-NX's when its overlay rules) is applied; the output follows docking live.
// fnxf_xiii_2 (2026-12-02): Anti-aliasing and Upscaler are no longer on the two modes' pages but on a page of their own,
// "Shared graphics settings", below Docked settings: one choice for both modes (the user: the page applied is the
// start's and docking in play does not change it, so FSR 3.1 chosen for the dock alone never ran after docking; one
// anti-aliasing for both also leaves the pre-pass one set of shader forms). The modes' pages keep Frame interval,
// Resolution and Dynamic resolution.
// fnxf_xiii_2 (2026-12-02, later): the modes' pages follow the console in play (the user: "make docked/handheld
// separate settings working when docking/undocking"). Apply hands both pages to renut_engine/console_mode.h; the
// mode is read once a frame and its page's frame interval, resolution and dynamic resolution rule from that frame
// on (render/dynamic_resolution.cpp). The game's scene has one size for the whole run: the larger of the two pages'
// resolutions (fnxf_xiii_2_render_height); the page with the smaller one draws its part of it.
// Settings file: fnxf_xiii_2_settings.ini next to the NRO, "key = value" lines (language, aa, upscaler, and for each
// mode handheld_ / docked_ interval, resolution, dynres). Applied at every start, over fnxf_xiii_2.toml's values of
// the same options.
// fnxf_xiii_2 (2026-10-28): an Achievements row opens a page of two lists, the unlocked achievements and all of them
// (the locked ones dimmed), on the background without the logo. The names come from <user data>/achievements/
// names.toml, which the game writes at each start from default.xex (backend/achievement_popup.cpp: none before the
// game has run once), a language pack's achievements.toml over them; the unlocked ones from the runtime's
// <user data>/achievements/<title id>.toml.
// fnxf_xiii_2 (2026-12-05): a Debug settings row (after Achievements) opens a page whose row "Check game files" reads
// every file named in the assets folder's fnxf_xiii_2_hashes.txt and compares its MD5 with the list's
// (asset_check.h): the result page counts them as Correct, Wrong and Missing, each opening the list of its files.
// Its second row, "Logging options", turns the log's flags on and off (kLogFlags: log_diagnostics, the game's own log,
// the texture and burst logs, log_verbose, log_noisy) for this run, and writes them into fnxf_xiii_2.toml when the page
// is left (log_verbose takes effect from the next start: the log is set up before the menu).
// Its third row, "Frame dump", does the same for the frame dump (kDumpOptions: fnxf_xiii_2_frame_dump on / off, frames
// a dump takes, textures on / off, their size limit).
// The menu's own text follows the Language row (kStrings: English, German, French, Spanish, Italian).
// fnxf_xiii_2 (2026-10-25): the Language row also lists the language packs in sdmc:/switch/fnxf_xiii-2/lang (each zip's
// language.ini name, cpu/fnxf_xiii_2_lang_pack.h): choosing one sets fnxf_xiii_2_lang to it and the game's language to the
// pack's base; the menu's text is then the pack's [port] menu_* strings (its base language's where one is missing).
#include "renut_engine/gpu/nx_shaders/boot_menu_switch.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <sstream>
#include <cstdio>
#include <ctime>
#include <cstdlib>
#include <cctype>
#include <cstring>
#include <string>
#include <vector>

#include <switch.h>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/system/flags.h>  // user_language
#include <rex/ui/switch_saltynx.h>  // fnxf_xiii_2 (2026-11-07): Reverse-NX's mode (BaseMode)

#include "renut_engine/console_mode.h"  // fnxf_xiii_2 (2026-12-02): both modes' pages for the run
#include "renut_engine/gpu/fnxf_xiii_2_renut_tuning.h"  // NextToExecutable
#include "renut_engine/gpu/nx_shaders/asset_check.h"  // fnxf_xiii_2 (2026-12-05): Debug settings, Check game files
#include "renut_engine/gpu/nx_shaders/early_exit.h"
#include "renut_engine/gpu/nx_shaders/prepass_screen.h"
#include "cpu/fnxf_xiii_2_lang_pack.h"  // fnxf_xiii_2 (2026-10-25): language packs
#include <toml++/toml.hpp>  // fnxf_xiii_2 (2026-10-28): the achievement lists

REXCVAR_DECLARE(int32_t, fnxf_xiii_2_frame_interval);        // renut_engine/frame_interval.cpp
REXCVAR_DECLARE(bool, fnxf_xiii_2_render_720p);              // cpu/fnxf_xiii_2_render_resolution.cpp
REXCVAR_DECLARE(bool, fnxf_xiii_2_diag_msaa_off);
REXCVAR_DECLARE(int32_t, fnxf_xiii_2_msaa_samples);  // render/surfaces.cpp (2026-11-06)            // render/surfaces.cpp
REXCVAR_DECLARE(int32_t, fnxf_xiii_2_renut_upscale_filter);  // render/draw.cpp
REXCVAR_DECLARE(int32_t, fnxf_xiii_2_fsr3);                   // render/fsr3.cpp (2026-11-07: Anti-aliasing FSR 3.1)
REXCVAR_DECLARE(std::string, fnxf_xiii_2_lang);              // cpu/fnxf_xiii_2_lang_pack.cpp
REXCVAR_DECLARE(int32_t, fnxf_xiii_2_diag_output);            // render/graphics_options.cpp (2026-11-07)
REXCVAR_DECLARE(int32_t, fnxf_xiii_2_render_height);         // cpu/fnxf_xiii_2_render_resolution.cpp (2026-11-07)
REXCVAR_DECLARE(int32_t, fnxf_xiii_2_drs);                    // render/dynamic_resolution.cpp (2026-11-07)
REXCVAR_DECLARE(int32_t, fnxf_xiii_2_drs_min);                // render/dynamic_resolution.cpp (2026-11-08)
// fnxf_xiii_2 (2026-12-05): the Logging options page's flags.
REXCVAR_DECLARE(bool, log_diagnostics);             // sdk/src/system/xobject.cpp
REXCVAR_DECLARE(bool, fnxf_xiii_2_diag_game_log);   // cpu/fnxf_xiii_2_game_log.cpp
REXCVAR_DECLARE(bool, fnxf_xiii_2_diag_log);        // render/textures.cpp
REXCVAR_DECLARE(bool, fnxf_xiii_2_diag_burst_log);  // render/draw.cpp
REXCVAR_DECLARE(bool, log_verbose);                 // sdk/src/core/logging.cpp
REXCVAR_DECLARE(bool, log_noisy);                   // sdk/src/core/logging.cpp
// fnxf_xiii_2 (2026-12-05): the Frame dump page's.
REXCVAR_DECLARE(bool, fnxf_xiii_2_frame_dump);                     // render/draw.cpp
REXCVAR_DECLARE(bool, fnxf_xiii_2_frame_dump_textures);            // render/draw.cpp
REXCVAR_DECLARE(int32_t, fnxf_xiii_2_frame_dump_textures_max_kb);  // render/draw.cpp
REXCVAR_DECLARE(int32_t, fnxf_xiii_2_frame_dump_frames);           // fnxf_xiii_2_renut_tuning.cpp
// fnxf_xiii_2 (2026-11-01): diagnostic: the game paces itself as on the console (fnxf_xiii_2_frame_interval 0), whatever the
// menu's Frame interval says.
REXCVAR_DEFINE_BOOL(fnxf_xiii_2_diag_game_frame_lock, false, "Game/Diagnostics",
                    "Diagnostic: the game's own 30 fps lock, as on the console (fnxf_xiii_2_frame_interval 0), over the boot "
                    "menu's Frame interval")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

REXCVAR_DEFINE_BOOL(fnxf_xiii_2_diag_boot_menu, false, "Game/Diagnostics",
                    "Opens the boot menu at every start, as A held does (a remote controller's A is not seen there)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

namespace renut::nxs {

namespace {

// fnxf_xiii_2 (2026-11-07): the graphics settings of one console mode (the Handheld and Docked settings pages).
struct Profile {
  int interval = 2;   // 1-4
  // fnxf_xiii_2 (2026-11-10): 1 by default: FF XIII-2's own 3D scene is 1280x720 (its start-up parameters, sub_82913BA8:
  // +24/+28 1280 x 720, where FF XIII's had 1024 x 576).
  int resolution = 1; // kResolutions: 0 = 1024x576, 1 = 1280x720, 2 = 1600x900, 3 = 1920x1080
  // fnxf_xiii_2 (2026-11-07): dynamic resolution (fnxf_xiii_2_drs): 0 off, else its lowest height in percent of the
  // Resolution's (fnxf_xiii_2_drs_min; kDynresChoices). 2026-11-08: the player picks the lowest. 2026-11-09: off by
  // default (the defaults are the game's own: FF XIII-2's 1280x720 scene, MSAA 2x, Lanczos, no dynamic resolution).
  int dynres = 0;
};
constexpr int kHandheld = 0, kDocked = 1;
constexpr const char *kModeKeys[] = {"handheld", "docked"};

// fnxf_xiii_2 (2026-11-20): handheld by default at the game's 1280x720 with dynamic resolution down to 50 % (the user's
// choice; earlier the same day 1024x576 without it); docked keeps the game's 1280x720 without dynamic resolution.
constexpr Profile HandheldDefaults() {
  Profile p;
  p.dynres = 50;
  return p;
}
// fnxf_xiii_2 (2026-12-02): docked by default with dynamic resolution 50 % - 100 % too (the user's choice; none until
// then). As the handheld one: for a new settings file and for Reset; a file that has docked_dynres keeps its value.
constexpr Profile DockedDefaults() {
  Profile p;
  p.dynres = 50;
  return p;
}

struct Settings {
  int language = 0;   // index into Choices() (kLanguages, then the language packs)
  Profile mode[2] = {HandheldDefaults(), DockedDefaults()};  // kHandheld, kDocked: the one of the mode the console is in rules (2026-12-02: in play too, console_mode.h)
  // fnxf_xiii_2 (2026-12-02): the Shared graphics settings page, for both modes (each mode's own until then).
  int aa = 1;         // 0 off, 1 MSAA 2x, 2 MSAA 4x, 3 MSAA 8x, 4 FSR 3.1 (kAaFsr3)
  // 1 Lanczos (the default), 2 FSR 1: each where the picture is enlarged, bilinear where it is reduced or kept
  // (render/draw.cpp). 2026-11-08: no Bilinear choice any more (a file's "bilinear" reads as Lanczos).
  int upscaler = 1;
};
constexpr int kShared = 2;  // the Shared graphics settings page (after kHandheld and kDocked)


struct Language {
  const char *key;
  const char *name;  // in its own language
  uint32_t xbox;     // XLanguage
};
constexpr Language kLanguages[] = {
    {"english", "English", 1}, {"german", "Deutsch", 3},   {"french", "Fran\xC3\xA7" "ais", 4},
    {"spanish", "Espa\xC3\xB1" "ol", 5}, {"italian", "Italiano", 6},
};
constexpr int kLanguageCount = int(sizeof(kLanguages) / sizeof(kLanguages[0]));
constexpr const char *kResolutions[] = {"1024x576", "1280x720", "1600x900", "1920x1080"};
constexpr int32_t kResolutionHeights[] = {576, 720, 900, 1080};  // fnxf_xiii_2_render_height
// fnxf_xiii_2 (2026-11-07): above 1280x720 with the game's EDRAM tiling and, at 1920x1080, its render target pool made
// larger (cpu/fnxf_xiii_2_render_resolution.cpp).
// fnxf_xiii_2 (2026-11-10): all four (cpu/fnxf_xiii_2_render_resolution.cpp: the scene and output sizes in the start-up
// parameters, the GUI's layout size, the pool).
constexpr int kResolutionCount = 4, kResolutionMenuCount = 4;
constexpr const char *kAa[] = {"Off", "MSAA 2x", "MSAA 4x", "MSAA 8x", "FSR 3.1"};  // the log's (the menu's: Strings)
constexpr const char *kAaKeys[] = {"off", "msaa", "msaa4", "msaa8", "fsr3"};
constexpr int32_t kAaSamples[] = {2, 2, 4, 8, 2};  // fnxf_xiii_2_msaa_samples for each (FSR 3.1: MSAA off)
constexpr int kAaCount = 5;
constexpr int kAaFsr3 = 4;  // fnxf_xiii_2 (2026-11-07): FSR 3.1, which also upscales at 1024x576
constexpr const char *kUpscalers[] = {"Bilinear", "Lanczos", "FSR 1"};  // the log's names (the menu's: Strings)
constexpr const char *kUpscalerKeys[] = {"bilinear", "lanczos", "fsr1"};
// fnxf_xiii_2 (2026-11-08): the Dynamic resolution row's choices: its lowest height (percent), 50 the lowest; Right
// raises it, and past 90 is off (the full height always).
constexpr int kDynresChoices[] = {50, 60, 70, 80, 90, 0};
constexpr int kDynresCount = int(sizeof(kDynresChoices) / sizeof(kDynresChoices[0]));
int DynresIndex(int value) {
  for (int i = 0; i < kDynresCount; i++)
    if (kDynresChoices[i] == value)
      return i;
  return 2;  // 70
}
// A settings file's value: "off", "on" (2026-11-07's files: 70), or a percent (the nearest choice, 50 at least).
int DynresFromText(const std::string &v) {
  if (v == "off")
    return 0;
  const int pct = std::atoi(v.c_str());
  if (v == "on" || pct <= 0)
    return 70;
  int best = 50;
  for (int c : kDynresChoices)
    if (c && std::abs(c - pct) < std::abs(best - pct))
      best = c;
  return best;
}

// fnxf_xiii_2 (2026-10-25): the menu's text in each language of kLanguages (same order), shown in the language selected
// on the Language row as it changes.
struct Strings {
  const char *title, *language, *interval, *resolution, *aa, *upscaler, *start, *off, *bilinear;
  const char *interval_value;  // printf format: the interval, then its frame rate at 60 Hz
  const char *note_language, *note_interval, *note_res_576, *note_res_720, *note_aa_off, *note_aa_msaa;
  const char *note_up_720, *note_up_bilinear, *note_up_lanczos, *note_up_fsr1, *note_start;
  const char *footer;  // two lines
  const char *reset, *note_reset;  // fnxf_xiii_2 (2026-10-25): "Reset settings"
  const char *note_aa_fsr3, *note_up_fsr3;  // fnxf_xiii_2 (2026-11-07): Anti-aliasing FSR 3.1, and the Upscaler row with it
  // fnxf_xiii_2 (2026-11-07): the Handheld / Docked settings pages.
  const char *handheld, *docked, *note_handheld, *note_docked, *current;
  // fnxf_xiii_2 (2026-11-07): Resolution 1600x900 and 1920x1080, and the Upscaler row above 1280x720.
  const char *note_res_900, *note_res_1080, *note_up_hi;
  const char *note_up_tv;  // fnxf_xiii_2 (2026-11-07): appended on the Docked page at 1280x720 and 1600x900
  const char *note_up_down_tv;  // fnxf_xiii_2 (2026-11-07): the Docked page at 1920x1080 (scaled down on a 720p TV)
  const char *sub_footer;
  const char *dynres, *on, *note_dynres;  // fnxf_xiii_2 (2026-11-07): the Dynamic resolution row
  const char *shared, *note_shared;       // fnxf_xiii_2 (2026-12-02): the Shared graphics settings row and page
};
constexpr Strings kStrings[] = {
    {   // English
        "Settings", "Language", "Frame interval", "Resolution", "Anti-aliasing", "Upscaler",
        "Start the game", "Off", "Bilinear", "%d  (%d fps at 60 Hz)",
        "The game's text and menus.",
        "Display refreshes a frame: 1 = every refresh. Prerendered movies always play at 30 fps.",
        "Experimental: the 3D scene at 1024x576, below the game's own: about 36% less GPU work, upscaled to the output.",
        "The game's own 3D resolution.",
        "No anti-aliasing.", "The game's own anti-aliasing.",
        "Not used at 1280x720.", "Bilinear: the cheapest, softer than the others.",
        "Lanczos when the picture is enlarged, bilinear when it is reduced.",
        "AMD FSR 1 when the picture is enlarged, bilinear when it is reduced.",
        "Saves these settings and starts the game.",
        "Up / Down: choose · A: open · Left / Right: change · +: start the game\n"
        "Hold A while the game starts to open this menu again.",
        "Reset settings", "Puts every setting back to its default (the language stays).",
        "AMD FSR 3.1: temporal anti-aliasing; it also upscales a lower resolution to the output.",
        "Done by FSR 3.1 (Anti-aliasing).",
        "Handheld settings", "Docked settings",
        "Graphics used when the game starts in handheld mode.",
        "Graphics used when the game starts docked (on a TV).",
        " The console is in this mode now.",
        "Experimental: the 3D scene at 1600x900, about 2.4x the GPU work of 1024x576. Best on a 1080p TV.",
        "Experimental: the 3D scene at 1920x1080, about 3.5x the GPU work of 1024x576. Best on a 1080p TV.",
        "Bilinear at this resolution.",
        " Used only when the console's TV resolution is 1080p.",
        "Bilinear, used only when the console's TV resolution is 720p (the picture is scaled down).",
        "Up / Down: choose \xC2\xB7 Left / Right: change \xC2\xB7 B: back",
        "Dynamic resolution", "On",
        "Lowers the 3D resolution in gameplay (down to the % shown) to keep the frame rate. Off: never.",
        "Shared graphics settings", "Graphics used in both modes: anti-aliasing and the upscaler.",
    },
    {   // Deutsch
        "Einstellungen", "Sprache", "Bildintervall", "Auflösung", "Kantenglättung",
        "Hochskalierung", "Spiel starten", "Aus", "Bilinear", "%d  (%d fps bei 60 Hz)",
        "Texte und Menüs des Spiels.",
        "Bildschirmaktualisierungen pro Bild: 1 = jede Aktualisierung. Vorgerenderte Filme laufen immer mit 30 fps.",
        "Experimentell: die 3D-Szene in 1024x576, unter der des Spiels: etwa 36 % weniger GPU-Last, auf die Ausgabe hochskaliert.",
        "Die originale 3D-Auflösung des Spiels.",
        "Keine Kantenglättung.", "Die eigene Kantenglättung des Spiels.",
        "Bei 1280x720 nicht verwendet.", "Bilinear: am sparsamsten, weicher als die anderen.",
        "Lanczos beim Vergrößern des Bildes, bilinear beim Verkleinern.",
        "AMD FSR 1 beim Vergrößern des Bildes, bilinear beim Verkleinern.",
        "Speichert diese Einstellungen und startet das Spiel.",
        "Oben / Unten: auswählen · A: öffnen · Links / Rechts: ändern · +: Spiel starten\n"
        "A beim Spielstart gedrückt halten, um dieses Menü erneut zu öffnen.",
        "Einstellungen zurücksetzen", "Setzt alle Einstellungen auf ihre Standardwerte zurück (die Sprache bleibt).",
        "AMD FSR 3.1: temporale Kantenglättung; skaliert eine niedrigere Auflösung auch auf die Ausgabe hoch.",
        "Übernimmt FSR 3.1 (Kantenglättung).",
        "Handheld-Einstellungen", "TV-Modus-Einstellungen",
        "Grafik, wenn das Spiel im Handheld-Modus startet.",
        "Grafik, wenn das Spiel im TV-Modus (angedockt) startet.",
        " Die Konsole ist gerade in diesem Modus.",
        "Experimentell: die 3D-Szene in 1600x900, etwa die 2,4-fache GPU-Last von 1024x576. Am besten an einem 1080p-Fernseher.",
        "Experimentell: die 3D-Szene in 1920x1080, etwa die 3,5-fache GPU-Last von 1024x576. Am besten an einem 1080p-Fernseher.",
        "Bei dieser Auflösung bilinear.",
        " Nur wenn die TV-Auflösung der Konsole 1080p ist.",
        "Bilinear, nur wenn die TV-Auflösung der Konsole 720p ist (das Bild wird verkleinert).",
        "Oben / Unten: auswählen \xC2\xB7 Links / Rechts: ändern \xC2\xB7 B: zurück",
        "Dynamische Auflösung", "An",
        "Senkt die 3D-Auflösung im Spiel (bis zum gezeigten %), um die Bildrate zu halten. Aus: nie.",
        "Gemeinsame Grafikeinstellungen", "Grafik für beide Modi: Kantenglättung und Hochskalierung.",
    },
    {   // Français
        "Paramètres", "Langue", "Intervalle d'image", "Résolution", "Anticrénelage",
        "Mise à l'échelle", "Lancer le jeu", "Désactivé", "Bilinéaire", "%d  (%d i/s à 60 Hz)",
        "Les textes et les menus du jeu.",
        "Rafraîchissements de l'écran par image : 1 = à chaque rafraîchissement. Les vidéos précalculées sont "
        "toujours lues à 30 i/s.",
        "Expérimental : la scène 3D en 1024x576, sous celle du jeu : environ 36 % de travail GPU en moins, mise à l'échelle de la sortie.",
        "La résolution 3D d'origine du jeu.",
        "Pas d'anticrénelage.", "L'anticrénelage d'origine du jeu.",
        "Non utilisée en 1280x720.", "Bilinéaire : le moins coûteux, plus doux que les autres.",
        "Lanczos quand l'image est agrandie, bilinéaire quand elle est réduite.",
        "AMD FSR 1 quand l'image est agrandie, bilinéaire quand elle est réduite.",
        "Enregistre ces paramètres et lance le jeu.",
        "Haut / Bas : choisir · A : ouvrir · Gauche / Droite : modifier · + : lancer le jeu\n"
        "Maintenez A au lancement du jeu pour rouvrir ce menu.",
        "Réinitialiser les paramètres",
        "Remet tous les paramètres à leur valeur par défaut (la langue est conservée).",
        "AMD FSR 3.1 : anticrénelage temporel ; agrandit aussi une résolution plus basse à celle de sortie.",
        "Assurée par FSR 3.1 (Anticrénelage).",
        "Paramètres mode portable", "Paramètres mode TV",
        "Graphismes utilisés quand le jeu démarre en mode portable.",
        "Graphismes utilisés quand le jeu démarre en mode TV (sur la station d'accueil).",
        " La console est dans ce mode actuellement.",
        "Expérimental : la scène 3D en 1600x900, environ 2,4 fois le travail GPU du 1024x576. Idéal sur un téléviseur 1080p.",
        "Expérimental : la scène 3D en 1920x1080, environ 3,5 fois le travail GPU du 1024x576. Idéal sur un téléviseur 1080p.",
        "Bilinéaire à cette résolution.",
        " Seulement si la résolution TV de la console est 1080p.",
        "Bilinéaire, seulement si la résolution TV de la console est 720p (l'image est réduite).",
        "Haut / Bas : choisir \xC2\xB7 Gauche / Droite : modifier \xC2\xB7 B : retour",
        "Résolution dynamique", "Activée",
        "Baisse la résolution 3D en jeu (jusqu'au % indiqué) pour tenir la fréquence d'images. Désactivée : jamais.",
        "Paramètres graphiques communs",
        "Graphismes utilisés dans les deux modes : anticrénelage et mise à l'échelle.",
    },
    {   // Español
        "Ajustes", "Idioma", "Intervalo de fotogramas", "Resolución", "Suavizado de bordes",
        "Escalado", "Iniciar el juego", "Desactivado", "Bilineal", "%d  (%d fps a 60 Hz)",
        "Los textos y menús del juego.",
        "Refrescos de pantalla por fotograma: 1 = cada refresco. Los vídeos prerrenderizados siempre se reproducen "
        "a 30 fps.",
        "Experimental: la escena 3D a 1024x576, por debajo de la del juego: alrededor de un 36 % menos de carga de GPU, escalada a la de salida.",
        "La resolución 3D original del juego.",
        "Sin suavizado de bordes.", "El suavizado de bordes propio del juego.",
        "No se usa a 1280x720.", "Bilineal: el más ligero, más suave que los demás.",
        "Lanczos al ampliar la imagen, bilineal al reducirla.",
        "AMD FSR 1 al ampliar la imagen, bilineal al reducirla.",
        "Guarda estos ajustes e inicia el juego.",
        "Arriba / Abajo: elegir · A: abrir · Izquierda / Derecha: cambiar · +: iniciar el juego\n"
        "Mantén pulsado A al iniciar el juego para volver a abrir este menú.",
        "Restablecer ajustes", "Devuelve todos los ajustes a sus valores predeterminados (el idioma se mantiene).",
        "AMD FSR 3.1: suavizado temporal; también escala una resolución menor a la de salida.",
        "Lo hace FSR 3.1 (Suavizado de bordes).",
        "Ajustes modo portátil", "Ajustes modo TV",
        "Gráficos usados cuando el juego se inicia en modo portátil.",
        "Gráficos usados cuando el juego se inicia en modo TV (en la base).",
        " La consola está ahora en este modo.",
        "Experimental: la escena 3D a 1600x900, unas 2,4 veces la carga de GPU de 1024x576. Mejor en un televisor 1080p.",
        "Experimental: la escena 3D a 1920x1080, unas 3,5 veces la carga de GPU de 1024x576. Mejor en un televisor 1080p.",
        "Bilineal a esta resolución.",
        " Solo si la resolución de TV de la consola es 1080p.",
        "Bilineal, solo si la resolución de TV de la consola es 720p (la imagen se reduce).",
        "Arriba / Abajo: elegir \xC2\xB7 Izquierda / Derecha: cambiar \xC2\xB7 B: volver",
        "Resolución dinámica", "Activada",
        "Baja la resolución 3D en el juego (hasta el % indicado) para mantener los fps. Desactivada: nunca.",
        "Ajustes gráficos comunes", "Gráficos usados en ambos modos: suavizado de bordes y escalado.",
    },
    {   // Italiano
        "Impostazioni", "Lingua", "Intervallo fotogrammi", "Risoluzione", "Anti-aliasing",
        "Upscaling", "Avvia il gioco", "Disattivato", "Bilineare", "%d  (%d fps a 60 Hz)",
        "I testi e i menu del gioco.",
        "Aggiornamenti dello schermo per fotogramma: 1 = ogni aggiornamento. I filmati pre-renderizzati sono "
        "sempre a 30 fps.",
        "Sperimentale: la scena 3D a 1024x576, sotto quella del gioco: circa il 36% di lavoro GPU in meno, con upscaling a quella di uscita.",
        "La risoluzione 3D originale del gioco.",
        "Nessun anti-aliasing.", "L'anti-aliasing originale del gioco.",
        "Non usato a 1280x720.", "Bilineare: il più leggero, più morbido degli altri.",
        "Lanczos quando l'immagine viene ingrandita, bilineare quando viene ridotta.",
        "AMD FSR 1 quando l'immagine viene ingrandita, bilineare quando viene ridotta.",
        "Salva queste impostazioni e avvia il gioco.",
        "Su / Giù: scegli · A: apri · Sinistra / Destra: cambia · +: avvia il gioco\n"
        "Tieni premuto A all'avvio del gioco per riaprire questo menu.",
        "Ripristina impostazioni", "Riporta tutte le impostazioni ai valori predefiniti (la lingua resta invariata).",
        "AMD FSR 3.1: anti-aliasing temporale; scala anche una risoluzione inferiore a quella di uscita.",
        "Lo esegue FSR 3.1 (Anti-aliasing).",
        "Impostazioni modalità portatile", "Impostazioni modalità TV",
        "Grafica usata quando il gioco si avvia in modalità portatile.",
        "Grafica usata quando il gioco si avvia in modalità TV (nella base).",
        " La console è ora in questa modalità.",
        "Sperimentale: la scena 3D a 1600x900, circa 2,4 volte il lavoro GPU di 1024x576. Ideale su un televisore 1080p.",
        "Sperimentale: la scena 3D a 1920x1080, circa 3,5 volte il lavoro GPU di 1024x576. Ideale su un televisore 1080p.",
        "Bilineare a questa risoluzione.",
        " Solo se la risoluzione TV della console è 1080p.",
        "Bilineare, solo se la risoluzione TV della console è 720p (l'immagine viene ridotta).",
        "Su / Giù: scegli \xC2\xB7 Sinistra / Destra: cambia \xC2\xB7 B: indietro",
        "Risoluzione dinamica", "Attivata",
        "Abbassa la risoluzione 3D in gioco (fino alla % indicata) per mantenere il frame rate. Disattivata: mai.",
        "Impostazioni grafiche comuni", "Grafica usata in entrambe le modalità: anti-aliasing e upscaling.",
    },
};

// fnxf_xiii_2 (2026-10-28): the achievement pages' text, in kLanguages' order; a language pack's [port] ach_* keys over
// its base language's.
struct AchStrings {
  const char *row, *note_row, *title, *unlocked, *all, *note_unlocked, *note_all, *none, *no_data, *footer_page,
      *footer_list;
  // fnxf_xiii_2 (2026-10-28): when an unlocked one was unlocked, in the console's time zone: {D} day, {M} month,
  // {Y} year, {h} hour, {m} minute (two digits each, the year four).
  const char *date;
};
constexpr AchStrings kAchStrings[] = {
    {"Achievements", "The achievements unlocked so far, and the whole list.", "Achievements",
     "Unlocked achievements", "All achievements", "The achievements you have unlocked.",
     "Every achievement in the game (the locked ones dimmed).", "No achievements unlocked yet.",
     "Start the game once to see its achievements here.", "Up / Down: choose \xC2\xB7 A: open \xC2\xB7 B: back",
     "Up / Down: scroll \xC2\xB7 B: back", "{M}/{D}/{Y}  {h}:{m}"},
    {"Erfolge", "Die bisher freigeschalteten Erfolge und die vollst\xC3\xA4ndige Liste.", "Erfolge",
     "Freigeschaltete Erfolge", "Alle Erfolge", "Die Erfolge, die du freigeschaltet hast.",
     "Alle Erfolge des Spiels (die gesperrten abgeblendet).", "Noch keine Erfolge freigeschaltet.",
     "Starte das Spiel einmal, um seine Erfolge hier zu sehen.",
     "Oben / Unten: ausw\xC3\xA4hlen \xC2\xB7 A: \xC3\xB6" "ffnen \xC2\xB7 B: zur\xC3\xBC" "ck",
     "Oben / Unten: bl\xC3\xA4ttern \xC2\xB7 B: zur\xC3\xBC" "ck", "{D}.{M}.{Y}  {h}:{m}"},
    {"Succ\xC3\xA8s", "Les succ\xC3\xA8s d\xC3\xA9verrouill\xC3\xA9s jusqu'ici, et la liste compl\xC3\xA8te.",
     "Succ\xC3\xA8s", "Succ\xC3\xA8s d\xC3\xA9verrouill\xC3\xA9s", "Tous les succ\xC3\xA8s",
     "Les succ\xC3\xA8s que vous avez d\xC3\xA9verrouill\xC3\xA9s.",
     "Tous les succ\xC3\xA8s du jeu (ceux \xC3\xA0 d\xC3\xA9verrouiller en gris\xC3\xA9).",
     "Aucun succ\xC3\xA8s d\xC3\xA9verrouill\xC3\xA9 pour l'instant.",
     "Lancez le jeu une fois pour voir ses succ\xC3\xA8s ici.",
     "Haut / Bas : choisir \xC2\xB7 A : ouvrir \xC2\xB7 B : retour", "Haut / Bas : d\xC3\xA9" "filer \xC2\xB7 B : retour",
     "{D}/{M}/{Y}  {h}:{m}"},
    {"Logros", "Los logros desbloqueados hasta ahora y la lista completa.", "Logros", "Logros desbloqueados",
     "Todos los logros", "Los logros que has desbloqueado.", "Todos los logros del juego (los bloqueados, atenuados).",
     "A\xC3\xBAn no has desbloqueado ning\xC3\xBAn logro.", "Inicia el juego una vez para ver aqu\xC3\xAD sus logros.",
     "Arriba / Abajo: elegir \xC2\xB7 A: abrir \xC2\xB7 B: volver", "Arriba / Abajo: desplazar \xC2\xB7 B: volver",
     "{D}/{M}/{Y}  {h}:{m}"},
    {"Obiettivi", "Gli obiettivi sbloccati finora e l'elenco completo.", "Obiettivi", "Obiettivi sbloccati",
     "Tutti gli obiettivi", "Gli obiettivi che hai sbloccato.", "Tutti gli obiettivi del gioco (quelli bloccati in grigio).",
     "Nessun obiettivo ancora sbloccato.", "Avvia il gioco una volta per vedere qui i suoi obiettivi.",
     "Su / Gi\xC3\xB9: scegli \xC2\xB7 A: apri \xC2\xB7 B: indietro", "Su / Gi\xC3\xB9: scorri \xC2\xB7 B: indietro", "{D}/{M}/{Y}  {h}:{m}"},
};
static_assert(sizeof(kStrings) / sizeof(kStrings[0]) == sizeof(kLanguages) / sizeof(kLanguages[0]),
              "a Strings for each language");

// fnxf_xiii_2 (2026-12-05): the Debug settings pages' text, in kLanguages' order; a language pack's [port] dbg_* keys over
// its base language's. The first (and so far only) row checks the assets folder's files against
// fnxf_xiii_2_hashes.txt (asset_check.h).
struct DbgStrings {
  const char *row, *note_row, *title, *check, *note_check, *checking, *file, *correct, *wrong, *missing,
      *note_correct, *note_wrong, *note_missing, *no_list, *none, *footer_page, *footer_checking, *footer_list;
  // fnxf_xiii_2 (2026-12-05): the Logging options row and page: a note for each flag (kLogFlags' order).
  const char *logging, *note_logging, *footer_logging;
  const char *note_log_diagnostics, *note_game_log, *note_texture_log, *note_burst_log, *note_verbose, *note_noisy;
  // fnxf_xiii_2 (2026-12-05): the Frame dump row and page.
  const char *frame_dump, *note_frame_dump, *note_dump, *note_dump_frames, *note_dump_textures, *note_dump_max_kb,
      *dump_all;
};
constexpr DbgStrings kDbgStrings[] = {
    {"Debug settings", "Tools for finding problems with the game's files.", "Debug settings", "Check game files",
     "Compares the files in the assets folder with fnxf_xiii_2_hashes.txt in that folder (MD5). It can take several "
     "minutes.",
     "Checking game files", "File", "Correct", "Wrong", "Missing", "Files that match the list.",
     "Files that differ from the list: damaged, or another version of the game.",
     "Files in the list that are not in the assets folder.",
     "fnxf_xiii_2_hashes.txt was not found in the assets folder (or has no file in it).", "No files.",
     "Up / Down: choose \xC2\xB7 A: open \xC2\xB7 B: back", "B: stop", "Up / Down: scroll \xC2\xB7 B: back",
     "Logging options",
     "What goes into the log (fnxf_xiii_2.toml next to the NRO). Changes are saved when you leave the page.",
     "Up / Down: choose \xC2\xB7 A, Left / Right: change \xC2\xB7 B: back",
     "The port's diagnostic reports: every 10 s (renderer, audio, loading, memory), slow loads, and the renderer's "
     "lines ([drs], [deko3d], ...).",
     "The game's own debug messages as [game] lines: its loader, scenes and errors.",
     "Every new texture, resolve target and memexport stream of the renderer. Many lines. Needs log_diagnostics.",
     "The renderer's memexport bursts while an area loads ([burst], [export]). Needs log_diagnostics.",
     "Every log level down to trace. From the next start (the log is set up before this menu).",
     "Lines written very often, left out otherwise. Needs log_verbose. Many lines.",
     "Frame dump", "ZL + ZR in the game writes frames into frame_dump next to the NRO. Saved when you leave the page.",
     "On: ZL + ZR together dumps the next frames into frame_dump/frame_N next to the NRO (every draw, its shaders and "
     "textures). The game is slow while it writes.",
     "How many frames in a row one dump takes.",
     "Off: only each frame's draws.txt and shaders (small and quick), no textures read back.",
     "Only textures up to this size are read back (level 0 at 4 bytes a texel), so long dumps stay small.",
     "All"},
    {"Debug-Einstellungen", "Werkzeuge, um Probleme mit den Spieldateien zu finden.", "Debug-Einstellungen",
     "Spieldateien pr\xC3\xBC" "fen",
     "Vergleicht die Dateien im Ordner assets mit fnxf_xiii_2_hashes.txt in diesem Ordner (MD5). Das kann einige "
     "Minuten dauern.",
     "Spieldateien werden gepr\xC3\xBC" "ft", "Datei", "Korrekt", "Fehlerhaft", "Fehlend",
     "Dateien, die mit der Liste \xC3\xBC" "bereinstimmen.",
     "Dateien, die von der Liste abweichen: besch\xC3\xA4" "digt oder eine andere Version des Spiels.",
     "Dateien der Liste, die im Ordner assets fehlen.",
     "fnxf_xiii_2_hashes.txt wurde im Ordner assets nicht gefunden (oder enth\xC3\xA4lt keine Datei).",
     "Keine Dateien.", "Oben / Unten: ausw\xC3\xA4hlen \xC2\xB7 A: \xC3\xB6" "ffnen \xC2\xB7 B: zur\xC3\xBC" "ck",
     "B: abbrechen", "Oben / Unten: bl\xC3\xA4ttern \xC2\xB7 B: zur\xC3\xBC" "ck",
     "Protokolloptionen",
     "Was ins Protokoll geschrieben wird (fnxf_xiii_2.toml neben der NRO). \xC3\x84nderungen werden beim Verlassen der "
     "Seite gespeichert.",
     "Oben / Unten: ausw\xC3\xA4hlen \xC2\xB7 A, Links / Rechts: \xC3\xA4ndern \xC2\xB7 B: zur\xC3\xBC" "ck",
     "Die Diagnoseberichte des Ports: alle 10 s (Renderer, Audio, Laden, Speicher), langsames Laden und die Zeilen des "
     "Renderers ([drs], [deko3d], ...).",
     "Die eigenen Debug-Meldungen des Spiels als [game]-Zeilen: Lader, Szenen und Fehler.",
     "Jede neue Textur, jedes Resolve-Ziel und jeder Memexport-Strom des Renderers. Viele Zeilen. Braucht "
     "log_diagnostics.",
     "Die Memexport-Sch\xC3\xBC" "be des Renderers beim Laden eines Gebiets ([burst], [export]). Braucht log_diagnostics.",
     "Alle Protokollstufen bis trace. Ab dem n\xC3\xA4" "chsten Start (das Protokoll wird vor diesem Men\xC3\xBC "
     "eingerichtet).",
     "Sehr h\xC3\xA4ufige Zeilen, die sonst fehlen. Braucht log_verbose. Viele Zeilen.",
     "Frame-Dump", "ZL + ZR im Spiel schreibt Bilder in frame_dump neben der NRO. Wird beim Verlassen der Seite "
     "gespeichert.",
     "An: ZL + ZR zusammen schreibt die n\xC3\xA4" "chsten Bilder in frame_dump/frame_N neben der NRO (jeder Draw, seine "
     "Shader und Texturen). Das Spiel ist w\xC3\xA4hrenddessen langsam.",
     "Wie viele Bilder hintereinander ein Dump umfasst.",
     "Aus: nur draws.txt und die Shader jedes Bildes (klein und schnell), keine Texturen zur\xC3\xBC" "ckgelesen.",
     "Nur Texturen bis zu dieser Gr\xC3\xB6\xC3\x9F" "e werden zur\xC3\xBC" "ckgelesen (Stufe 0 mit 4 Byte pro "
     "Texel), damit lange Dumps klein bleiben.",
     "Alle"},
    {"Param\xC3\xA8tres de d\xC3\xA9" "bogage", "Des outils pour trouver les probl\xC3\xA8mes des fichiers du jeu.",
     "Param\xC3\xA8tres de d\xC3\xA9" "bogage", "V\xC3\xA9rifier les fichiers du jeu",
     "Compare les fichiers du dossier assets avec fnxf_xiii_2_hashes.txt de ce dossier (MD5). Cela peut prendre "
     "plusieurs minutes.",
     "V\xC3\xA9rification des fichiers du jeu", "Fichier", "Corrects", "Incorrects", "Manquants",
     "Les fichiers conformes \xC3\xA0 la liste.",
     "Les fichiers diff\xC3\xA9rents de la liste : endommag\xC3\xA9s, ou d'une autre version du jeu.",
     "Les fichiers de la liste absents du dossier assets.",
     "fnxf_xiii_2_hashes.txt est introuvable dans le dossier assets (ou ne contient aucun fichier).",
     "Aucun fichier.", "Haut / Bas : choisir \xC2\xB7 A : ouvrir \xC2\xB7 B : retour", "B : arr\xC3\xAAter",
     "Haut / Bas : d\xC3\xA9" "filer \xC2\xB7 B : retour",
     "Options du journal",
     "Ce qui est \xC3\xA9" "crit dans le journal (fnxf_xiii_2.toml \xC3\xA0 c\xC3\xB4t\xC3\xA9 du NRO). Les "
     "changements sont enregistr\xC3\xA9s en quittant la page.",
     "Haut / Bas : choisir \xC2\xB7 A, Gauche / Droite : modifier \xC2\xB7 B : retour",
     "Les rapports de diagnostic du portage : toutes les 10 s (rendu, audio, chargement, m\xC3\xA9moire), les "
     "chargements lents et les lignes du moteur de rendu ([drs], [deko3d], ...).",
     "Les messages de d\xC3\xA9" "bogage du jeu en lignes [game] : son chargeur, ses sc\xC3\xA8nes et ses erreurs.",
     "Chaque nouvelle texture, cible de resolve et flux memexport du moteur de rendu. Beaucoup de lignes. "
     "N\xC3\xA9" "cessite log_diagnostics.",
     "Les rafales memexport du moteur de rendu pendant le chargement d'une zone ([burst], [export]). N\xC3\xA9" "cessite "
     "log_diagnostics.",
     "Tous les niveaux du journal jusqu'\xC3\xA0 trace. Au prochain lancement (le journal est pr\xC3\xAAt avant ce "
     "menu).",
     "Des lignes tr\xC3\xA8s fr\xC3\xA9quentes, omises sinon. N\xC3\xA9" "cessite log_verbose. Beaucoup de lignes.",
     "Capture d'images", "ZL + ZR en jeu enregistre des images dans frame_dump \xC3\xA0 c\xC3\xB4t\xC3\xA9 du NRO. "
     "Enregistr\xC3\xA9 en quittant la page.",
     "Activ\xC3\xA9" "e : ZL + ZR ensemble enregistre les images suivantes dans frame_dump/frame_N \xC3\xA0 "
     "c\xC3\xB4t\xC3\xA9 du NRO (chaque draw, ses shaders et textures). Le jeu ralentit pendant l'\xC3\xA9" "criture.",
     "Combien d'images d'affil\xC3\xA9" "e prend une capture.",
     "D\xC3\xA9" "sactiv\xC3\xA9" "es : seulement draws.txt et les shaders de chaque image (petit et rapide), sans "
     "relire les textures.",
     "Seules les textures jusqu'\xC3\xA0 cette taille sont relues (niveau 0 \xC3\xA0 4 octets par texel), pour que "
     "les longues captures restent petites.",
     "Toutes"},
    {"Ajustes de depuraci\xC3\xB3n", "Herramientas para encontrar problemas con los archivos del juego.",
     "Ajustes de depuraci\xC3\xB3n", "Comprobar archivos del juego",
     "Compara los archivos de la carpeta assets con fnxf_xiii_2_hashes.txt de esa carpeta (MD5). Puede tardar "
     "varios minutos.",
     "Comprobando archivos del juego", "Archivo", "Correctos", "Err\xC3\xB3neos", "Ausentes",
     "Archivos que coinciden con la lista.",
     "Archivos distintos de la lista: da\xC3\xB1" "ados o de otra versi\xC3\xB3n del juego.",
     "Archivos de la lista que no est\xC3\xA1n en la carpeta assets.",
     "No se encontr\xC3\xB3 fnxf_xiii_2_hashes.txt en la carpeta assets (o no contiene ning\xC3\xBAn archivo).",
     "Ning\xC3\xBAn archivo.", "Arriba / Abajo: elegir \xC2\xB7 A: abrir \xC2\xB7 B: volver", "B: detener",
     "Arriba / Abajo: desplazar \xC2\xB7 B: volver",
     "Opciones de registro",
     "Lo que se escribe en el registro (fnxf_xiii_2.toml junto al NRO). Los cambios se guardan al salir de la "
     "p\xC3\xA1gina.",
     "Arriba / Abajo: elegir \xC2\xB7 A, Izquierda / Derecha: cambiar \xC2\xB7 B: volver",
     "Los informes de diagn\xC3\xB3stico del port: cada 10 s (renderizado, audio, carga, memoria), las cargas lentas "
     "y las l\xC3\xADneas del renderizador ([drs], [deko3d], ...).",
     "Los mensajes de depuraci\xC3\xB3n del propio juego como l\xC3\xADneas [game]: su cargador, escenas y errores.",
     "Cada textura nueva, destino de resolve y flujo memexport del renderizador. Muchas l\xC3\xADneas. Necesita "
     "log_diagnostics.",
     "Las r\xC3\xA1" "fagas memexport del renderizador al cargar una zona ([burst], [export]). Necesita log_diagnostics.",
     "Todos los niveles de registro hasta trace. Desde el pr\xC3\xB3ximo inicio (el registro se prepara antes de este "
     "men\xC3\xBA).",
     "L\xC3\xADneas muy frecuentes que normalmente se omiten. Necesita log_verbose. Muchas l\xC3\xADneas.",
     "Volcado de fotogramas", "ZL + ZR en el juego guarda fotogramas en frame_dump junto al NRO. Se guarda al salir de "
     "la p\xC3\xA1gina.",
     "Activado: ZL + ZR a la vez vuelca los siguientes fotogramas en frame_dump/frame_N junto al NRO (cada draw, sus "
     "shaders y texturas). El juego va lento mientras escribe.",
     "Cu\xC3\xA1ntos fotogramas seguidos toma un volcado.",
     "Desactivado: solo draws.txt y los shaders de cada fotograma (peque\xC3\xB1o y r\xC3\xA1pido), sin leer las "
     "texturas.",
     "Solo se leen las texturas de hasta este tama\xC3\xB1o (nivel 0 a 4 bytes por texel), para que los volcados "
     "largos sean peque\xC3\xB1os.",
     "Todas"},
    {"Impostazioni di debug", "Strumenti per trovare problemi con i file del gioco.", "Impostazioni di debug",
     "Verifica file del gioco",
     "Confronta i file della cartella assets con fnxf_xiii_2_hashes.txt in quella cartella (MD5). Pu\xC3\xB2 "
     "richiedere diversi minuti.",
     "Verifica dei file del gioco", "File", "Corretti", "Errati", "Mancanti", "File che corrispondono all'elenco.",
     "File diversi dall'elenco: danneggiati o di un'altra versione del gioco.",
     "File dell'elenco che non sono nella cartella assets.",
     "fnxf_xiii_2_hashes.txt non trovato nella cartella assets (o non contiene alcun file).", "Nessun file.",
     "Su / Gi\xC3\xB9: scegli \xC2\xB7 A: apri \xC2\xB7 B: indietro", "B: interrompi",
     "Su / Gi\xC3\xB9: scorri \xC2\xB7 B: indietro",
     "Opzioni di log",
     "Cosa viene scritto nel log (fnxf_xiii_2.toml accanto al NRO). Le modifiche vengono salvate quando lasci la "
     "pagina.",
     "Su / Gi\xC3\xB9: scegli \xC2\xB7 A, Sinistra / Destra: cambia \xC2\xB7 B: indietro",
     "I rapporti diagnostici del port: ogni 10 s (renderer, audio, caricamento, memoria), i caricamenti lenti e le righe "
     "del renderer ([drs], [deko3d], ...).",
     "I messaggi di debug del gioco come righe [game]: il suo caricatore, le scene e gli errori.",
     "Ogni nuova texture, destinazione di resolve e flusso memexport del renderer. Molte righe. Richiede "
     "log_diagnostics.",
     "Le raffiche memexport del renderer durante il caricamento di una zona ([burst], [export]). Richiede "
     "log_diagnostics.",
     "Tutti i livelli di log fino a trace. Dal prossimo avvio (il log viene preparato prima di questo menu).",
     "Righe molto frequenti, altrimenti omesse. Richiede log_verbose. Molte righe.",
     "Dump dei fotogrammi", "ZL + ZR nel gioco scrive fotogrammi in frame_dump accanto al NRO. Salvato quando lasci "
     "la pagina.",
     "Attivato: ZL + ZR insieme scrive i fotogrammi successivi in frame_dump/frame_N accanto al NRO (ogni draw, i suoi "
     "shader e texture). Il gioco rallenta mentre scrive.",
     "Quanti fotogrammi di fila prende un dump.",
     "Disattivato: solo draws.txt e gli shader di ogni fotogramma (piccolo e veloce), senza rileggere le texture.",
     "Vengono rilette solo le texture fino a questa dimensione (livello 0 a 4 byte per texel), cos\xC3\xAC i dump "
     "lunghi restano piccoli.",
     "Tutte"},
};
static_assert(sizeof(kDbgStrings) / sizeof(kDbgStrings[0]) == sizeof(kLanguages) / sizeof(kLanguages[0]),
              "a DbgStrings for each language");

// fnxf_xiii_2 (2026-10-25): the Language row's choices: the game's languages, then the language packs.
struct Choice {
  std::string key;   // the settings file's value: kLanguages' key, or the pack's name (its zip's)
  std::string name;  // in its own language
  uint32_t xbox = 1; // user_language (kLanguages' type)
  std::string pack;  // fnxf_xiii_2_lang ("" for the game's own)
  Strings strings{};
  AchStrings ach{};  // fnxf_xiii_2 (2026-10-28)
  DbgStrings dbg{};  // fnxf_xiii_2 (2026-12-05)
  int base = 0;      // kLanguages' index of the game's language under it
};
std::vector<fnxf_xiii_2::LangPack> g_packs;  // the Strings' text points into these
std::vector<Choice> g_choices;

// A pack's text for a format string: only when it has the same conversions as the base's (a wrong one would crash).
bool SameConversions(const char *a, const char *b) {
  auto count = [](const char *s) {
    int n = 0;
    for (; *s; ++s)
      if (*s == '%')
        n += s[1] == 'd' ? 1 : 100;
    return n;
  };
  return count(a) == count(b);
}

void BuildChoices() {
  g_choices.clear();
  for (int i = 0; i < kLanguageCount; i++)
    g_choices.push_back(
        {kLanguages[i].key, kLanguages[i].name, kLanguages[i].xbox, "", kStrings[i], kAchStrings[i], kDbgStrings[i], i});
  g_packs = fnxf_xiii_2::ListLangPacks();
  for (const fnxf_xiii_2::LangPack &p : g_packs) {
    int base = 0;
    for (int i = 0; i < kLanguageCount; i++)
      if (p.base == kLanguages[i].key)
        base = i;
    Choice c{p.name,          p.display_name,     kLanguages[base].xbox, p.name, kStrings[base], kAchStrings[base],
             kDbgStrings[base], base};
    struct Field {
      const char *key;
      const char *Strings::*member;
    };
    static constexpr Field kFields[] = {
        {"menu_title", &Strings::title}, {"menu_language", &Strings::language},
        {"menu_interval", &Strings::interval}, {"menu_resolution", &Strings::resolution},
        {"menu_aa", &Strings::aa}, {"menu_upscaler", &Strings::upscaler}, {"menu_start", &Strings::start},
        {"menu_off", &Strings::off}, {"menu_bilinear", &Strings::bilinear},
        {"menu_interval_value", &Strings::interval_value}, {"menu_note_language", &Strings::note_language},
        {"menu_note_interval", &Strings::note_interval}, {"menu_note_res_576", &Strings::note_res_576},
        {"menu_note_res_720", &Strings::note_res_720}, {"menu_note_aa_off", &Strings::note_aa_off},
        {"menu_note_aa_msaa", &Strings::note_aa_msaa}, {"menu_note_up_720", &Strings::note_up_720},
        {"menu_note_up_bilinear", &Strings::note_up_bilinear}, {"menu_note_up_lanczos", &Strings::note_up_lanczos},
        {"menu_note_up_fsr1", &Strings::note_up_fsr1}, {"menu_note_start", &Strings::note_start},
        {"menu_footer", &Strings::footer}, {"menu_reset", &Strings::reset}, {"menu_note_reset", &Strings::note_reset},
        {"menu_note_aa_fsr3", &Strings::note_aa_fsr3}, {"menu_note_up_fsr3", &Strings::note_up_fsr3},
        {"menu_handheld", &Strings::handheld}, {"menu_docked", &Strings::docked},
        {"menu_note_handheld", &Strings::note_handheld}, {"menu_note_docked", &Strings::note_docked},
        {"menu_current", &Strings::current}, {"menu_note_res_900", &Strings::note_res_900},
        {"menu_note_res_1080", &Strings::note_res_1080}, {"menu_note_up_hi", &Strings::note_up_hi},
        {"menu_note_up_tv", &Strings::note_up_tv}, {"menu_note_up_down_tv", &Strings::note_up_down_tv},
        {"menu_sub_footer", &Strings::sub_footer},
        {"menu_dynres", &Strings::dynres}, {"menu_on", &Strings::on}, {"menu_note_dynres", &Strings::note_dynres},
        {"menu_shared", &Strings::shared}, {"menu_note_shared", &Strings::note_shared},  // fnxf_xiii_2 (2026-12-02)
    };
    for (const Field &f : kFields) {
      auto it = p.port.find(f.key);
      if (it == p.port.end() || it->second.empty())
        continue;
      if (f.member == &Strings::interval_value && !SameConversions(it->second.c_str(), c.strings.interval_value))
        continue;
      c.strings.*f.member = it->second.c_str();
    }
    // fnxf_xiii_2 (2026-10-28): the achievement pages' text.
    struct AchField {
      const char *key;
      const char *AchStrings::*member;
    };
    static constexpr AchField kAchFields[] = {
        {"menu_achievements", &AchStrings::row}, {"menu_note_achievements", &AchStrings::note_row},
        {"ach_title", &AchStrings::title}, {"ach_unlocked", &AchStrings::unlocked}, {"ach_all", &AchStrings::all},
        {"ach_note_unlocked", &AchStrings::note_unlocked}, {"ach_note_all", &AchStrings::note_all},
        {"ach_none", &AchStrings::none}, {"ach_no_data", &AchStrings::no_data},
        {"ach_footer", &AchStrings::footer_page}, {"ach_list_footer", &AchStrings::footer_list},
        {"ach_date", &AchStrings::date},
    };
    for (const AchField &f : kAchFields) {
      auto it = p.port.find(f.key);
      if (it != p.port.end() && !it->second.empty())
        c.ach.*f.member = it->second.c_str();
    }
    // fnxf_xiii_2 (2026-12-05): the Debug settings pages' text.
    struct DbgField {
      const char *key;
      const char *DbgStrings::*member;
    };
    static constexpr DbgField kDbgFields[] = {
        {"menu_debug", &DbgStrings::row}, {"menu_note_debug", &DbgStrings::note_row},
        {"dbg_title", &DbgStrings::title}, {"dbg_check", &DbgStrings::check},
        {"dbg_note_check", &DbgStrings::note_check}, {"dbg_checking", &DbgStrings::checking},
        {"dbg_file", &DbgStrings::file}, {"dbg_correct", &DbgStrings::correct}, {"dbg_wrong", &DbgStrings::wrong},
        {"dbg_missing", &DbgStrings::missing}, {"dbg_note_correct", &DbgStrings::note_correct},
        {"dbg_note_wrong", &DbgStrings::note_wrong}, {"dbg_note_missing", &DbgStrings::note_missing},
        {"dbg_no_list", &DbgStrings::no_list}, {"dbg_none", &DbgStrings::none},
        {"dbg_footer", &DbgStrings::footer_page}, {"dbg_checking_footer", &DbgStrings::footer_checking},
        {"dbg_list_footer", &DbgStrings::footer_list},
        {"dbg_logging", &DbgStrings::logging}, {"dbg_note_logging", &DbgStrings::note_logging},
        {"dbg_logging_footer", &DbgStrings::footer_logging},
        {"dbg_note_log_diagnostics", &DbgStrings::note_log_diagnostics},
        {"dbg_note_game_log", &DbgStrings::note_game_log}, {"dbg_note_texture_log", &DbgStrings::note_texture_log},
        {"dbg_note_burst_log", &DbgStrings::note_burst_log}, {"dbg_note_verbose", &DbgStrings::note_verbose},
        {"dbg_note_noisy", &DbgStrings::note_noisy},
        {"dbg_frame_dump", &DbgStrings::frame_dump}, {"dbg_note_frame_dump", &DbgStrings::note_frame_dump},
        {"dbg_note_dump", &DbgStrings::note_dump}, {"dbg_note_dump_frames", &DbgStrings::note_dump_frames},
        {"dbg_note_dump_textures", &DbgStrings::note_dump_textures},
        {"dbg_note_dump_max_kb", &DbgStrings::note_dump_max_kb},
        {"dbg_dump_all", &DbgStrings::dump_all},
    };
    for (const DbgField &f : kDbgFields) {
      auto it = p.port.find(f.key);
      if (it != p.port.end() && !it->second.empty())
        c.dbg.*f.member = it->second.c_str();
    }
    g_choices.push_back(c);
  }
}

std::string SettingsPath() {
  return fnxf_xiii_2::renut_gpu::NextToExecutable("fnxf_xiii_2_settings.ini").string();
}

std::string Trim(const std::string &s) {
  size_t a = 0, b = s.size();
  while (a < b && (s[a] == ' ' || s[a] == '\t'))
    a++;
  while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n'))
    b--;
  return s.substr(a, b - a);
}

int IndexOf(const char *const *keys, int count, const std::string &v, int fallback) {
  for (int i = 0; i < count; i++)
    if (v == keys[i])
      return i;
  return fallback;
}

// False when the file does not exist.
bool Load(Settings &s) {
  FILE *f = std::fopen(SettingsPath().c_str(), "r");
  if (!f)
    return false;
  // fnxf_xiii_2 (2026-12-02): "aa" and "upscaler" are the Shared page's (no prefix). A file of before has them for each
  // mode (handheld_aa, docked_aa, ...): the Handheld page's then, the Docked page's where the file has only that one,
  // and FSR 3.1 when either page had it; a line without a prefix, when the file has one, goes before them.
  int old_aa[2] = {-1, -1}, old_upscaler[2] = {-1, -1};
  bool shared_aa = false, shared_upscaler = false;
  char line[256];
  while (std::fgets(line, sizeof(line), f)) {
    const std::string l = Trim(line);
    if (l.empty() || l[0] == '#' || l[0] == ';')
      continue;
    const size_t eq = l.find('=');
    if (eq == std::string::npos)
      continue;
    std::string key = Trim(l.substr(0, eq));
    const std::string value = Trim(l.substr(eq + 1));
    if (key == "language") {
      for (int i = 0; i < int(g_choices.size()); i++)
        if (value == g_choices[i].key)
          s.language = i;
      continue;
    }
    if (key == "shaders_all")  // fnxf_xiii_2 (2026-11-19): the "Compile all shader sets" row's, removed the same day
      continue;
    // fnxf_xiii_2 (2026-11-07): "handheld_aa", "docked_aa", ...; a key without the prefix (the files before the two
    // pages) sets both modes.
    int first = kHandheld, last = kDocked;
    bool prefixed = false;
    for (int m = 0; m < 2; m++) {
      const std::string prefix = std::string(kModeKeys[m]) + "_";
      if (key.compare(0, prefix.size(), prefix) == 0) {
        key = key.substr(prefix.size());
        first = last = m;
        prefixed = true;
      }
    }
    if (key == "aa") {
      const int aa = value == "smaa" ? 1 : IndexOf(kAaKeys, kAaCount, value, -1);  // "smaa": the removed option (MSAA 2x)
      if (aa < 0) {
        // unknown: the default stays
      } else if (prefixed) {
        old_aa[first] = aa;
      } else {
        s.aa = aa;
        shared_aa = true;
      }
      continue;
    }
    if (key == "upscaler") {
      const int upscaler = value == "fsr1" ? 2 : 1;  // fnxf_xiii_2 (2026-11-08): "bilinear" and "off" (older files) are Lanczos
      if (prefixed) {
        old_upscaler[first] = upscaler;
      } else {
        s.upscaler = upscaler;
        shared_upscaler = true;
      }
      continue;
    }
    for (int m = first; m <= last; m++) {
      Profile &p = s.mode[m];
      if (key == "interval") {
        p.interval = std::clamp(std::atoi(value.c_str()), 1, 4);
      } else if (key == "resolution") {
        p.resolution = std::min(IndexOf(kResolutions, kResolutionCount, value, p.resolution), kResolutionMenuCount - 1);  // fnxf_xiii_2 (2026-11-20): unknown: the mode's default
      } else if (key == "dynres") {
        p.dynres = DynresFromText(value);  // fnxf_xiii_2 (2026-11-07; a percent since 2026-11-08)
      }
    }
  }
  std::fclose(f);
  if (!shared_aa) {
    if (old_aa[kHandheld] == kAaFsr3 || old_aa[kDocked] == kAaFsr3)
      s.aa = kAaFsr3;
    else if (old_aa[kHandheld] >= 0)
      s.aa = old_aa[kHandheld];
    else if (old_aa[kDocked] >= 0)
      s.aa = old_aa[kDocked];
  }
  if (!shared_upscaler) {
    if (old_upscaler[kHandheld] >= 0)
      s.upscaler = old_upscaler[kHandheld];
    else if (old_upscaler[kDocked] >= 0)
      s.upscaler = old_upscaler[kDocked];
  }
  return true;
}

void Save(const Settings &s) {
  const std::string path = SettingsPath();
  const std::string tmp = path + ".tmp";
  FILE *f = std::fopen(tmp.c_str(), "w");
  if (!f) {
    REXLOG_WARN("[menu] could not write {}", path);
    return;
  }
  std::fprintf(f,
               "# fnxf_xiii_2 boot menu settings. Hold A while the game starts to open the\n"
               "# menu again; delete this file to see it at the next start.\n"
               "language = %s\n",
               g_choices[s.language].key.c_str());
  std::fprintf(f, "aa = %s\nupscaler = %s\n", kAaKeys[s.aa], kUpscalerKeys[s.upscaler]);  // fnxf_xiii_2 (2026-12-02): shared
  for (int m = 0; m < 2; m++) {
    const Profile &p = s.mode[m];
    const char *k = kModeKeys[m];
    const std::string dynres = p.dynres ? std::to_string(p.dynres) : std::string("off");
    std::fprintf(f, "%s_interval = %d\n%s_resolution = %s\n%s_dynres = %s\n", k, p.interval, k,
                 kResolutions[p.resolution], k, dynres.c_str());
  }
  std::fclose(f);
  std::remove(path.c_str());
  if (std::rename(tmp.c_str(), path.c_str()) != 0)
    REXLOG_WARN("[menu] could not write {}", path);
}

// fnxf_xiii_2 (2026-11-07): whether the Upscaler row means something: not with FSR 3.1 (it upscales itself); at 1024x576
// always; at 1280x720 and 1600x900 docked only, where a 1080p TV gets a 1920x1080 output the picture is upscaled to
// (1280x720: by the scan-out, backend/present.cpp; 1600x900: by the game's upscale draw); at 1920x1080 never.
// fnxf_xiii_2 (2026-11-08): and with dynamic resolution at every resolution (the lowered picture is enlarged).
// fnxf_xiii_2 (2026-12-02): 'aa' the Shared page's.
bool UpscalerUsable(int aa, const Profile &p, int mode) {
  return aa != kAaFsr3 &&
         (p.resolution == 0 || p.dynres != 0 || (mode == 1 && (p.resolution == 1 || p.resolution == 2)));
}

// fnxf_xiii_2 (2026-11-07): the console's mode as the game should take it: Reverse-NX's when its overlay rules, else the
// console's.
bool DockedNow() {
  if (REXCVAR_GET(fnxf_xiii_2_diag_output) == 2)
    return true;  // the test of a docked 1080p output in hand: the Docked page's settings too
  rex::ui::switch_saltynx::Start();  // finds Reverse-NX's block (nothing without SaltyNX; again later is harmless)
  return rex::ui::switch_saltynx::BaseMode(appletGetOperationMode() == AppletOperationMode_Console);
}

// fnxf_xiii_2 (2026-11-21): which anti-aliasing the two modes' pages ask for: bit 0 a page with FSR 3.1, bit 1 one without
// (-1: Apply not run). The shader pre-pass compiles for both pages, not only the one this start applies.
// fnxf_xiii_2 (2026-12-02): one anti-aliasing for both modes now (the Shared page): 1 with FSR 3.1, 2 without, never 3.
int g_fsr3_modes = -1;

void Apply(const Settings &settings) {
  g_fsr3_modes = settings.aa == kAaFsr3 ? 1 : 2;
  const int aa = settings.aa;
  const bool docked = DockedNow();
  const Profile &s = settings.mode[docked ? kDocked : kHandheld];
  const Choice &language = g_choices[settings.language];
  REXCVAR_SET(user_language, language.xbox);
  REXCVAR_SET(fnxf_xiii_2_lang, language.pack);  // fnxf_xiii_2 (2026-10-25): a language pack, or none
  const bool game_lock = REXCVAR_GET(fnxf_xiii_2_diag_game_frame_lock);
  REXCVAR_SET(fnxf_xiii_2_frame_interval, game_lock ? 0 : int32_t(s.interval));
  REXCVAR_SET(fnxf_xiii_2_render_720p, false);
  // fnxf_xiii_2 (2026-12-02): the scene at the larger of the two pages' resolutions (was the start mode's page's): the
  // game makes its scene once, and the mode with the smaller one draws its part of it (render/dynamic_resolution.cpp).
  const int scene = std::max(settings.mode[kHandheld].resolution, settings.mode[kDocked].resolution);
  REXCVAR_SET(fnxf_xiii_2_render_height, kResolutionHeights[scene]);  // fnxf_xiii_2 (2026-11-07): up to 1920x1080
  REXCVAR_SET(fnxf_xiii_2_diag_msaa_off, aa == 0 || aa == kAaFsr3);  // FSR 3.1 reads single-sampled targets
  REXCVAR_SET(fnxf_xiii_2_fsr3, int32_t(aa == kAaFsr3));
  REXCVAR_SET(fnxf_xiii_2_msaa_samples, kAaSamples[aa]);
  // The Upscaler where it means something (UpscalerUsable), else bilinear (a 1:1 or downscaling draw: render/draw.cpp
  // uses the bilinear shader for those anyway).
  // fnxf_xiii_2 (2026-12-02): where it means something in either mode (the option is read once; in the mode where
  // nothing is enlarged the draws take the bilinear shader by their own sizes).
  const bool usable = UpscalerUsable(aa, settings.mode[kHandheld], kHandheld) ||
                      UpscalerUsable(aa, settings.mode[kDocked], kDocked);
  const int32_t filter = !usable ? 4 : settings.upscaler == 2 ? 3 : 1;
  REXCVAR_SET(fnxf_xiii_2_renut_upscale_filter, filter);
  REXCVAR_SET(fnxf_xiii_2_drs, int32_t(s.dynres != 0));  // fnxf_xiii_2 (2026-11-07): render/dynamic_resolution.cpp
  if (s.dynres)
    REXCVAR_SET(fnxf_xiii_2_drs_min, int32_t(s.dynres));  // fnxf_xiii_2 (2026-11-08): the lowest height the player chose
  // fnxf_xiii_2 (2026-12-02): both pages for the run (the two options above are the start mode's, read only without them).
  auto page = [&](const Profile &p) {
    fnxf_xiii_2::console_mode::Page out;
    out.interval = game_lock ? 0 : p.interval;
    out.height = kResolutionHeights[p.resolution];
    out.dynres = p.dynres;
    return out;
  };
  fnxf_xiii_2::console_mode::SetPages(page(settings.mode[kHandheld]), page(settings.mode[kDocked]), docked);
  REXLOG_INFO("[menu] settings ({} mode now): language {} (Xbox language {}), anti-aliasing {}, upscaler {} "
              "(fnxf_xiii_2_renut_upscale_filter {}), the scene {}",
              docked ? "docked" : "handheld", language.key, language.xbox, kAa[aa],
              aa == kAaFsr3 ? "FSR 3.1" : !usable ? "bilinear" : kUpscalers[settings.upscaler], filter,
              kResolutions[scene]);
  for (int m = 0; m < 2; ++m) {
    const Profile &p = settings.mode[m];
    if (p.dynres)
      REXLOG_INFO("[menu] {} page: frame interval {}, resolution {}, dynamic resolution down to {}%", kModeKeys[m],
                  p.interval, kResolutions[p.resolution], p.dynres);
    else
      REXLOG_INFO("[menu] {} page: frame interval {}, resolution {}, dynamic resolution off", kModeKeys[m], p.interval,
                  kResolutions[p.resolution]);
  }
}

// fnxf_xiii_2 (2026-10-28): the achievement lists' data (see the top of the file).
struct AchEntry {
  uint32_t id = 0, gamerscore = 0;
  std::map<std::string, std::string> text;  // "label_english", "description_german", "locked_french", ...
};
struct AchData {
  bool loaded = false;
  std::vector<AchEntry> list;  // by id
  std::map<uint32_t, uint64_t> unlocked;  // id -> when (a Windows FILETIME, UTC: the runtime's unlock file)
  std::map<std::string, std::map<uint32_t, std::map<std::string, std::string>>> packs;  // pack -> id -> label, ...
};
std::filesystem::path g_user_root;
AchData g_ach;

std::string ReadText(const std::filesystem::path &path) {
  std::ifstream in(path, std::ios::binary);
  std::ostringstream text;
  if (in)
    text << in.rdbuf();
  return text.str();
}

void LoadAchievements() {
  if (g_ach.loaded)
    return;
  g_ach.loaded = true;
  if (g_user_root.empty())
    return;
  const std::filesystem::path dir = g_user_root / "achievements";
  std::string title_id;
  try {
    const std::string text = ReadText(dir / "names.toml");
    if (text.empty())
      return;
    const toml::table table = toml::parse(text);
    title_id = table["title_id"].value_or<std::string>("");
    if (const toml::array *list = table["achievements"].as_array()) {
      for (const toml::node &node : *list) {
        const toml::table *t = node.as_table();
        if (!t)
          continue;
        AchEntry e;
        e.id = uint32_t((*t)["id"].value_or<int64_t>(0));
        e.gamerscore = uint32_t((*t)["gamerscore"].value_or<int64_t>(0));
        for (const auto &[key, value] : *t)
          if (const auto *str = value.as_string())
            e.text[std::string(key.str())] = str->get();
        if (e.id)
          g_ach.list.push_back(std::move(e));
      }
    }
  } catch (const toml::parse_error &e) {
    REXLOG_WARN("[menu] {}: {}", (dir / "names.toml").string(), e.what());
  }
  std::sort(g_ach.list.begin(), g_ach.list.end(), [](const AchEntry &a, const AchEntry &b) { return a.id < b.id; });
  if (title_id.empty())
    return;
  try {
    const std::string text = ReadText(dir / (title_id + ".toml"));
    if (!text.empty()) {
      const toml::table table = toml::parse(text);
      if (const toml::table *unlocked = table["unlocked"].as_table())
        for (const auto &[key, value] : *unlocked) {
          const toml::table *t = value.as_table();
          const int64_t when = t ? (*t)["filetime"].value_or<int64_t>(0) : 0;
          g_ach.unlocked[uint32_t(std::strtoul(std::string(key.str()).c_str(), nullptr, 10))] = uint64_t(when);
        }
    }
  } catch (const toml::parse_error &e) {
    REXLOG_WARN("[menu] the unlocked achievements: {}", e.what());
  }
  REXLOG_INFO("[menu] {} achievements, {} unlocked", g_ach.list.size(), g_ach.unlocked.size());
}

// A language pack's achievements.toml (label, description, unachieved_description by id), read once a pack.
const std::map<uint32_t, std::map<std::string, std::string>> &PackAchievements(const std::string &pack) {
  auto [it, added] = g_ach.packs.try_emplace(pack);
  if (!added || pack.empty())
    return it->second;
  const std::vector<uint8_t> file = fnxf_xiii_2::ReadPackFile(pack, "achievements.toml");
  if (file.empty())
    return it->second;
  try {
    const toml::table table = toml::parse(std::string_view(reinterpret_cast<const char *>(file.data()), file.size()));
    if (const toml::array *list = table["achievements"].as_array()) {
      for (const toml::node &node : *list) {
        const toml::table *t = node.as_table();
        if (!t)
          continue;
        const uint32_t id = uint32_t((*t)["id"].value_or<int64_t>(0));
        for (const char *key : {"label", "description", "unachieved_description"}) {
          std::string v = (*t)[key].value_or<std::string>("");
          if (id && !v.empty())
            it->second[id][key] = std::move(v);
        }
      }
    }
  } catch (const toml::parse_error &e) {
    REXLOG_WARN("[menu] {}'s achievements.toml: {}", pack, e.what());
  }
  return it->second;
}

// An achievement's text in the menu's language: the pack's, else its base language's, else English.
std::string AchText(const AchEntry &e, const Choice &c, const char *field, const char *pack_field) {
  if (!c.pack.empty()) {
    const auto &pack = PackAchievements(c.pack);
    auto a = pack.find(e.id);
    if (a != pack.end()) {
      auto v = a->second.find(pack_field);
      if (v != a->second.end())
        return v->second;
    }
  }
  for (const char *lang : {kLanguages[c.base].key, "english"}) {
    auto v = e.text.find(std::string(field) + "_" + lang);
    if (v != e.text.end() && !v->second.empty())
      return v->second;
  }
  return {};
}

// fnxf_xiii_2 (2026-10-28): a FILETIME (100 ns since 1601, UTC) as the language's date and time in the console's time
// zone (its location setting); "" for none.
std::string UnlockDate(uint64_t filetime, const char *format) {
  constexpr uint64_t kEpochDelta = 116'444'736'000'000'000ULL;  // 1601 to 1970, in 100 ns
  if (filetime <= kEpochDelta || !format)
    return {};
  const uint64_t posix = (filetime - kEpochDelta) / 10'000'000ULL;
  int Y, M, D, h, m;
  TimeCalendarTime cal{};
  TimeCalendarAdditionalInfo info{};
  if (R_SUCCEEDED(timeToCalendarTimeWithMyRule(posix, &cal, &info))) {
    Y = cal.year, M = cal.month, D = cal.day, h = cal.hour, m = cal.minute;
  } else {
    const time_t t = time_t(posix);
    struct tm tm {};
    gmtime_r(&t, &tm);
    Y = tm.tm_year + 1900, M = tm.tm_mon + 1, D = tm.tm_mday, h = tm.tm_hour, m = tm.tm_min;
  }
  char buf[8];
  std::string out;
  for (const char *p = format; *p; ++p) {
    if (p[0] == '{' && p[1] && p[2] == '}') {
      const char k = p[1];
      if (k == 'Y')
        std::snprintf(buf, sizeof(buf), "%04d", Y);
      else
        std::snprintf(buf, sizeof(buf), "%02d", k == 'M' ? M : k == 'D' ? D : k == 'h' ? h : k == 'm' ? m : 0);
      out += buf;
      p += 2;
      continue;
    }
    out += *p;
  }
  return out;
}

std::string IntervalText(const Strings &t, int n) {
  char text[96];
  std::snprintf(text, sizeof(text), t.interval_value, n, 60 / n);
  return text;
}

// fnxf_xiii_2 (2026-12-05): the Debug settings pages of options (Logging options, Frame dump): cvars set for this run and
// written to fnxf_xiii_2.toml next to the NRO (read at every start, before this menu) when their page is left. An
// on / off flag, or a number from a list of choices. Each one's note in DbgStrings.
struct TomlOption {
  const char *name;                // the cvar, and its toml key
  bool &(*flag)();                 // an on / off option, or
  int32_t &(*number)();            // a number from choices
  const int32_t *choices;
  int count;
  const char *DbgStrings::*note;
  const char *DbgStrings::*zero = nullptr;  // a number's 0 shown as this (nullptr: Off)
  bool kb = false;                          // a number of KB: shown as KB / MB
};
constexpr int32_t kDumpFrames[] = {1, 2, 3, 4};
constexpr int32_t kDumpMaxKb[] = {0, 64, 256, 1024, 4096};
const TomlOption kLogOptions[] = {
    {"log_diagnostics", &FLAGS_log_diagnostics_storage_, nullptr, nullptr, 0, &DbgStrings::note_log_diagnostics},
    {"fnxf_xiii_2_diag_game_log", &FLAGS_fnxf_xiii_2_diag_game_log_storage_, nullptr, nullptr, 0,
     &DbgStrings::note_game_log},
    {"fnxf_xiii_2_diag_log", &FLAGS_fnxf_xiii_2_diag_log_storage_, nullptr, nullptr, 0, &DbgStrings::note_texture_log},
    {"fnxf_xiii_2_diag_burst_log", &FLAGS_fnxf_xiii_2_diag_burst_log_storage_, nullptr, nullptr, 0,
     &DbgStrings::note_burst_log},
    {"log_verbose", &FLAGS_log_verbose_storage_, nullptr, nullptr, 0, &DbgStrings::note_verbose},
    {"log_noisy", &FLAGS_log_noisy_storage_, nullptr, nullptr, 0, &DbgStrings::note_noisy},
};
const TomlOption kDumpOptions[] = {
    {"fnxf_xiii_2_frame_dump", &FLAGS_fnxf_xiii_2_frame_dump_storage_, nullptr, nullptr, 0, &DbgStrings::note_dump},
    {"fnxf_xiii_2_frame_dump_frames", nullptr, &FLAGS_fnxf_xiii_2_frame_dump_frames_storage_, kDumpFrames,
     int(std::size(kDumpFrames)), &DbgStrings::note_dump_frames},
    {"fnxf_xiii_2_frame_dump_textures", &FLAGS_fnxf_xiii_2_frame_dump_textures_storage_, nullptr, nullptr, 0,
     &DbgStrings::note_dump_textures},
    {"fnxf_xiii_2_frame_dump_textures_max_kb", nullptr, &FLAGS_fnxf_xiii_2_frame_dump_textures_max_kb_storage_,
     kDumpMaxKb, int(std::size(kDumpMaxKb)), &DbgStrings::note_dump_max_kb, &DbgStrings::dump_all, true},
};
struct OptionPage {
  const TomlOption *options;
  int count;
  const char *DbgStrings::*title;
};
const OptionPage kOptionPages[] = {
    {kLogOptions, int(std::size(kLogOptions)), &DbgStrings::logging},
    {kDumpOptions, int(std::size(kDumpOptions)), &DbgStrings::frame_dump},
};

std::string OptionValue(const TomlOption &o, const Strings &t, const DbgStrings &d) {
  if (o.flag)
    return o.flag() ? t.on : t.off;
  const int32_t v = o.number();
  if (v == 0)
    return o.zero ? d.*o.zero : t.off;
  if (o.kb)
    return v >= 1024 && v % 1024 == 0 ? std::to_string(v / 1024) + " MB" : std::to_string(v) + " KB";
  return std::to_string(v);
}

// A flag switched; a number to the next (step 1) or previous (-1) choice, from the nearest one when the toml had
// another value.
void StepOption(const TomlOption &o, int step) {
  if (o.flag) {
    o.flag() = !o.flag();
    return;
  }
  int32_t &v = o.number();
  int i = 0;
  while (i < o.count && o.choices[i] < v)
    i++;
  // between two choices (or past the last), "at" is a place half a step before the next larger one
  const int at = i < o.count && o.choices[i] == v ? i : step > 0 ? i - 1 : i;
  v = o.choices[((at + step) % o.count + o.count) % o.count];
}

// A page's options written into fnxf_xiii_2.toml: a top-level "name = ..." line of each replaced, or added before the
// first table (or at the end); every other line kept as it was. The file is made when there is none.
void SaveOptions(const OptionPage &page) {
  const std::filesystem::path path = fnxf_xiii_2::renut_gpu::NextToExecutable("fnxf_xiii_2.toml");
  std::vector<std::string> lines;
  bool crlf = false;
  {
    std::ifstream in(path, std::ios::binary);
    std::string line;
    while (std::getline(in, line)) {
      if (!line.empty() && line.back() == '\r') {
        line.pop_back();
        crlf = true;
      }
      lines.push_back(line);
    }
  }
  for (int n = 0; n < page.count; n++) {
    const TomlOption &o = page.options[n];
    const std::string text =
        std::string(o.name) + " = " + (o.flag ? (o.flag() ? "true" : "false") : std::to_string(o.number()));
    size_t table = lines.size();
    bool done = false;
    for (size_t i = 0; i < lines.size() && !done; i++) {
      const std::string t = Trim(lines[i]);
      if (!t.empty() && t[0] == '[') {
        table = i;
        break;
      }
      const size_t eq = t.find('=');
      if (eq != std::string::npos && Trim(t.substr(0, eq)) == o.name) {
        lines[i] = text;
        done = true;
      }
    }
    if (!done)
      lines.insert(lines.begin() + ptrdiff_t(table), text);
  }
  std::string out;
  for (const std::string &l : lines)
    out += l + (crlf ? "\r\n" : "\n");
  std::ofstream file(path, std::ios::binary | std::ios::trunc);
  file.write(out.data(), std::streamsize(out.size()));
  REXLOG_INFO("[menu] {} options written to {}{}", page.options[0].name, path.string(), file.good() ? "" : " (FAILED)");
}

// fnxf_xiii_2 (2026-12-05): Debug settings after Achievements.
enum Row {
  kRowLanguage, kRowHandheld, kRowDocked, kRowShared, kRowAchievements, kRowDebug, kRowReset, kRowStart, kRowCount
};
// fnxf_xiii_2 (2026-12-05): the Debug settings pages: the page (its rows: Check game files), the check running, its
// result (Correct, Wrong, Missing: counts), and one of those as a list of files.
// fnxf_xiii_2 (2026-12-05): and a page of options (the page's other rows: kOptionPages).
enum DbgLevel { kDbgPage, kDbgChecking, kDbgResult, kDbgList, kDbgOptions };
constexpr int kDbgRowCount = 1 + int(std::size(kOptionPages));  // Check game files, Logging options, Frame dump
constexpr const char *kAssetsDir = "sdmc:/switch/fnxf_xiii-2/assets";
// fnxf_xiii_2 (2026-11-07): the rows of a mode's settings page.
// fnxf_xiii_2 (2026-12-02): a mode's page has Frame interval, Resolution and Dynamic resolution; the Shared page
// (kShared) Anti-aliasing and Upscaler.
enum SubRow { kSubInterval, kSubResolution, kSubAa, kSubUpscaler, kSubDynres };
constexpr SubRow kModeRows[] = {kSubInterval, kSubResolution, kSubDynres};
constexpr SubRow kSharedRows[] = {kSubAa, kSubUpscaler};
int SubRowCount(int sub) { return sub == kShared ? 2 : 3; }
SubRow SubRowAt(int sub, int index) { return sub == kShared ? kSharedRows[index] : kModeRows[index]; }

// Returns false when the software was closed from HOME.
bool ShowMenu(Settings &s, PadState &pad) {
  PlFontData font{};
  const bool pl = R_SUCCEEDED(plInitialize(PlServiceType_User));
  if (pl)
    plGetSharedFontByType(&font, PlSharedFontType_Standard);
  bool keep_going = true;
  {
    PrepassScreen screen;
    // fnxf_xiii_2 (2026-11-07): 1920x1080 docked on a 1080p TV, switched as the console is docked or not (below).
    const char *const kArt = "sdmc:/switch/fnxf_xiii-2/assets/nxeart";
    bool hd = ScreenWants1080p();
    screen.Init(kArt, static_cast<const uint8_t *>(font.address), font.size, hd ? 1.5f : 1.0f);
    ScreenFramebuffer sfb;
    bool have_fb = sfb.Open(hd);
    Framebuffer &fb = sfb.fb;
    int selected = kRowLanguage;  // the first row (not "Start the game": A held at start opens the menu)
    // fnxf_xiii_2 (2026-11-07): a mode's settings page open (kHandheld / kDocked), -1 none; its selected row.
    // fnxf_xiii_2 (2026-12-02): or kShared, the Shared graphics settings page.
    int sub = -1, sub_selected = 0;
    int docked_now = DockedNow() ? kDocked : kHandheld;
    // fnxf_xiii_2 (2026-10-28): 0 the settings, 1 the achievements page (its two lists), 2 a list (list_all: every one).
    int level = 0, page_selected = 0, list_selected = 0;
    bool list_all = false;
    // fnxf_xiii_2 (2026-12-05): the Debug settings pages (DbgLevel, -1: none open); the result page's row (0 correct,
    // 1 wrong, 2 missing), the list's selected file; the check itself.
    int dbg = -1, dbg_selected = 0, dbg_result_selected = 0, dbg_list_selected = 0;
    AssetCheck check;
    u64 dbg_drawn_at = 0;
    int opt_page = 0, opt_selected = 0;  // kDbgOptions: kOptionPages' page, its row
    bool opt_changed = false;            // an option changed since the toml was written
    bool dirty = true;
    int drawn = 0;  // both buffers drawn after a change
    u64 held_since = 0, last_repeat = 0;
    u64 held_buttons = 0;
    const u64 freq = armGetSystemTickFreq();
    for (;;) {
      if (!appletMainLoop()) {
        keep_going = false;
        break;
      }
      // fnxf_xiii_2 (2026-11-07): docked or not now (the pages' notes), and the screen's size with it.
      {
        const int mode_now = rex::ui::switch_saltynx::BaseMode(appletGetOperationMode() == AppletOperationMode_Console)
                                 ? kDocked
                                 : kHandheld;
        if (mode_now != docked_now) {
          docked_now = mode_now;
          dirty = true;
        }
        const bool want = ScreenWants1080p();
        if (want != hd) {
          hd = want;
          sfb.Close();
          screen.Init(kArt, static_cast<const uint8_t *>(font.address), font.size, hd ? 1.5f : 1.0f);
          have_fb = sfb.Open(hd);
          dirty = true;
        }
      }
      padUpdate(&pad);
      u64 down = padGetButtonsDown(&pad);
      const u64 buttons = padGetButtons(&pad);
      // Held direction: repeats after 0.4 s, 8 a second.
      constexpr u64 kDirs = HidNpadButton_AnyUp | HidNpadButton_AnyDown | HidNpadButton_AnyLeft | HidNpadButton_AnyRight;
      const u64 now = armGetSystemTick();
      if ((buttons & kDirs) != held_buttons) {
        held_buttons = buttons & kDirs;
        held_since = last_repeat = now;
      } else if (held_buttons && now - held_since > freq * 4 / 10 && now - last_repeat > freq / 8) {
        last_repeat = now;
        down |= held_buttons;
      }
      // fnxf_xiii_2 (2026-12-05): the Debug settings pages. + starts the game from them, except while the check runs.
      if (dbg >= 0) {
        const int vstep = (down & HidNpadButton_AnyDown) ? 1 : (down & HidNpadButton_AnyUp) ? -1 : 0;
        if (dbg == kDbgChecking) {
          check.Step(50.0);  // the card read in steps of about 50 ms: the page drawn between them
          if (down & HidNpadButton_B) {
            check.Cancel();
            dbg = kDbgPage;
            dirty = true;
          } else if (check.state() != AssetCheck::State::kRunning) {
            dbg = check.state() == AssetCheck::State::kDone ? kDbgResult : kDbgPage;
            dbg_result_selected = 0;
            if (check.state() == AssetCheck::State::kDone) {
              REXLOG_INFO("[menu] game files checked against {}: {} correct, {} wrong, {} missing", AssetCheck::kListName,
                          check.correct.size(), check.wrong.size(), check.missing.size());
              int logged = 0;
              for (const std::string &f : check.wrong)
                if (logged++ < 50)
                  REXLOG_INFO("[menu]   wrong: {}", f);
              logged = 0;
              for (const std::string &f : check.missing)
                if (logged++ < 50)
                  REXLOG_INFO("[menu]   missing: {}", f);
            }
            dirty = true;
          } else if (armGetSystemTick() - dbg_drawn_at > freq / 4) {
            dirty = true;  // the progress, 4 times a second
          }
        } else {
          if (down & HidNpadButton_Plus)
            break;
          if (dbg == kDbgPage) {
            if (vstep)
              dbg_selected = (dbg_selected + kDbgRowCount + vstep) % kDbgRowCount;
            if ((down & HidNpadButton_A) && dbg_selected >= 1) {
              dbg = kDbgOptions;
              opt_page = dbg_selected - 1;
              opt_selected = 0;
            } else if (down & HidNpadButton_A) {
              check.Start(kAssetsDir);
              dbg = check.state() == AssetCheck::State::kRunning ? kDbgChecking : kDbgPage;
              if (check.state() == AssetCheck::State::kNoList)
                REXLOG_INFO("[menu] game file check: no {} in {}", AssetCheck::kListName, kAssetsDir);
            }
            if (down & HidNpadButton_B) {
              check.Cancel();  // the results go with the page
              dbg = -1;
            }
          } else if (dbg == kDbgOptions) {
            const OptionPage &page = kOptionPages[opt_page];
            if (vstep)
              opt_selected = (opt_selected + page.count + vstep) % page.count;
            const int step = (down & HidNpadButton_AnyLeft) ? -1 : (down & (HidNpadButton_A | HidNpadButton_AnyRight)) ? 1 : 0;
            if (step) {
              StepOption(page.options[opt_selected], step);
              opt_changed = true;
              dirty = true;
            }
            if (down & HidNpadButton_B) {
              if (opt_changed)
                SaveOptions(page);
              opt_changed = false;
              dbg = kDbgPage;
            }
          } else if (dbg == kDbgResult) {
            if (vstep)
              dbg_result_selected = (dbg_result_selected + 3 + vstep) % 3;
            if (down & HidNpadButton_A) {
              dbg = kDbgList;
              dbg_list_selected = 0;
            }
            if (down & HidNpadButton_B)
              dbg = kDbgPage;
          } else {
            const std::vector<std::string> &files =
                dbg_result_selected == 0 ? check.correct : dbg_result_selected == 1 ? check.wrong : check.missing;
            const int n = int(files.size());
            if (vstep && n)
              dbg_list_selected = (dbg_list_selected + n + vstep) % n;
            if (down & HidNpadButton_B)
              dbg = kDbgResult;
          }
          if (down & (HidNpadButton_A | HidNpadButton_B) || vstep)
            dirty = true;
        }
      } else
      // fnxf_xiii_2 (2026-11-07): a mode's settings page: Up / Down, Left / Right, B back (+ starts the game).
      if (sub >= 0) {
        if (down & HidNpadButton_Plus)
          break;
        Profile &p = s.mode[sub == kShared ? kHandheld : sub];  // (a mode's rows only: the Shared page has none of them)
        const int n = SubRowCount(sub);
        if (down & HidNpadButton_AnyUp)
          sub_selected = (sub_selected + n - 1) % n;
        if (down & HidNpadButton_AnyDown)
          sub_selected = (sub_selected + 1) % n;
        const int step = (down & HidNpadButton_AnyRight) ? 1 : (down & HidNpadButton_AnyLeft) ? -1 : 0;
        if (step) {
          switch (SubRowAt(sub, sub_selected)) {
          case kSubInterval: p.interval = (p.interval - 1 + 4 + step) % 4 + 1; break;
          case kSubResolution: p.resolution = (std::min(p.resolution, kResolutionMenuCount - 1) + kResolutionMenuCount + step) %
                                             kResolutionMenuCount; break;
          case kSubAa: s.aa = (s.aa + kAaCount + step) % kAaCount; break;
          case kSubUpscaler:
            // fnxf_xiii_2 (2026-12-02): for both modes: changed whatever one mode's resolution makes of it (it is used
            // where the picture is enlarged); not with FSR 3.1, which upscales itself.
            if (s.aa != kAaFsr3)
              s.upscaler = s.upscaler == 2 ? 1 : 2;  // fnxf_xiii_2 (2026-11-08): Lanczos or FSR 1
            break;
          case kSubDynres:  // fnxf_xiii_2 (2026-11-07; the lowest height since 2026-11-08)
            p.dynres = kDynresChoices[(DynresIndex(p.dynres) + kDynresCount + step) % kDynresCount];
            break;
          default: break;
          }
        }
        if (down & HidNpadButton_B)
          sub = -1;
        if (down & (HidNpadButton_B | kDirs))
          dirty = true;
      } else
      // fnxf_xiii_2 (2026-10-28): the achievement pages: B back, Up / Down through the page's rows or the list.
      if (level > 0) {
        const int vstep = (down & HidNpadButton_AnyDown) ? 1 : (down & HidNpadButton_AnyUp) ? -1 : 0;
        if (level == 1) {
          if (vstep)
            page_selected ^= 1;
          if (down & HidNpadButton_A) {
            level = 2;
            list_all = page_selected == 1;
            list_selected = 0;
          }
        } else if (vstep) {
          int n = 0;
          for (const AchEntry &e : g_ach.list)
            n += list_all || g_ach.unlocked.count(e.id) ? 1 : 0;
          if (n)
            list_selected = (list_selected + n + vstep) % n;
        }
        if (down & HidNpadButton_B)
          level--;
        if (down & (HidNpadButton_A | HidNpadButton_B) || vstep)
          dirty = true;
      } else {
      if (down & HidNpadButton_AnyUp) {
        selected = (selected + kRowCount - 1) % kRowCount;
        dirty = true;
      }
      if (down & HidNpadButton_AnyDown) {
        selected = (selected + 1) % kRowCount;
        dirty = true;
      }
      // A starts the game only on "Start the game" (on a setting it does nothing). + starts from anywhere.
      if ((down & HidNpadButton_Plus) || ((down & HidNpadButton_A) && selected == kRowStart))
        break;
      // fnxf_xiii_2 (2026-11-07): a mode's settings page.
      // fnxf_xiii_2 (2026-12-02): or the Shared graphics settings page.
      if ((down & HidNpadButton_A) && (selected == kRowHandheld || selected == kRowDocked || selected == kRowShared)) {
        sub = selected == kRowHandheld ? kHandheld : selected == kRowDocked ? kDocked : kShared;
        sub_selected = 0;
        dirty = true;
      }
      // fnxf_xiii_2 (2026-12-05): the Debug settings page.
      if ((down & HidNpadButton_A) && selected == kRowDebug) {
        dbg = kDbgPage;
        dbg_selected = 0;
        dirty = true;
      }
      // fnxf_xiii_2 (2026-10-28): the achievements page.
      if ((down & HidNpadButton_A) && selected == kRowAchievements) {
        LoadAchievements();
        level = 1;
        page_selected = 0;
        dirty = true;
      }
      // fnxf_xiii_2 (2026-10-25): "Reset settings": every setting back to its default; the language stays (the menu
      // would otherwise switch to English under the player).
      if ((down & HidNpadButton_A) && selected == kRowReset) {
        const int language = s.language;
        s = Settings{};
        s.language = language;
        dirty = true;
      }
      const int step = (down & HidNpadButton_AnyRight) ? 1 : (down & HidNpadButton_AnyLeft) ? -1 : 0;
      if (step) {
        switch (selected) {
        case kRowLanguage: {
          const int n = int(g_choices.size());
          s.language = (s.language + n + step) % n;
          break;
        }
        default: break;
        }
        dirty = true;
      }
      }  // level 0
      if (dirty) {
        dirty = false;
        drawn = 0;
      }
      if (have_fb && drawn < 2 && dbg >= 0) {
        // fnxf_xiii_2 (2026-12-05): the Debug settings pages.
        const DbgStrings &d = g_choices[s.language].dbg;
        MenuText m;
        m.arrows = false;
        const std::string counts[3] = {std::to_string(check.correct.size()), std::to_string(check.wrong.size()),
                                       std::to_string(check.missing.size())};
        const char *const names[3] = {d.correct, d.wrong, d.missing};
        const char *const notes[3] = {d.note_correct, d.note_wrong, d.note_missing};
        if (dbg == kDbgPage) {
          m.title = d.title;
          m.rows.push_back({d.check, "", true});
          m.rows.push_back({d.logging, "", true});
          m.rows.push_back({d.frame_dump, "", true});
          m.selected = dbg_selected;
          m.note = dbg_selected == 1 ? d.note_logging : dbg_selected == 2 ? d.note_frame_dump
                   : check.state() == AssetCheck::State::kNoList ? d.no_list : d.note_check;
          m.footer = d.footer_page;
        } else if (dbg == kDbgOptions) {
          // the options by their toml names, with their values
          const Strings &t = g_choices[s.language].strings;
          const OptionPage &page = kOptionPages[opt_page];
          m.title = d.*page.title;
          m.arrows = true;
          for (int i = 0; i < page.count; i++)
            m.rows.push_back({page.options[i].name, OptionValue(page.options[i], t, d), true});
          m.selected = opt_selected;
          m.note = d.*page.options[opt_selected].note;
          m.footer = d.footer_logging;
        } else if (dbg == kDbgChecking) {
          m.title = d.checking;
          const size_t total = check.FileCount(), done = std::min(check.FilesDone() + 1, total);
          m.rows.push_back({d.file, std::to_string(done) + " / " + std::to_string(total), true});
          for (int i = 0; i < 3; i++)
            m.rows.push_back({names[i], counts[i], true});
          m.selected = 0;
          m.note = check.CurrentFile().empty()
                       ? std::string()
                       : check.CurrentFile() + "  (" + std::to_string(check.CurrentPercent()) + "%)";
          m.footer = d.footer_checking;
          dbg_drawn_at = armGetSystemTick();
        } else if (dbg == kDbgResult) {
          m.title = d.title;
          for (int i = 0; i < 3; i++)
            m.rows.push_back({names[i], counts[i], true});
          m.selected = dbg_result_selected;
          m.note = notes[dbg_result_selected];
          m.footer = d.footer_page;
        } else {
          // 15 files at a time, the selected one kept in view (as the achievement lists).
          m.plain = true;
          const std::vector<std::string> &files =
              dbg_result_selected == 0 ? check.correct : dbg_result_selected == 1 ? check.wrong : check.missing;
          m.title = std::string(names[dbg_result_selected]) + "  \xC2\xB7  " + counts[dbg_result_selected];
          constexpr int kVisible = 15;
          const int n = int(files.size());
          const int first = std::clamp(dbg_list_selected - kVisible / 2, 0, std::max(n - kVisible, 0));
          for (int i = first; i < std::min(n, first + kVisible); i++)
            m.rows.push_back({files[i], "", true});
          m.selected = dbg_list_selected - first;
          m.note = n ? notes[dbg_result_selected] : d.none;
          m.footer = d.footer_list;
        }
        u32 stride = 0;
        auto *pixels = static_cast<uint32_t *>(framebufferBegin(&fb, &stride));
        screen.DrawMenu(pixels, stride / 4, m);
        sfb.End();
        drawn++;
      } else if (have_fb && drawn < 2 && sub >= 0) {
        // fnxf_xiii_2 (2026-11-07): a mode's settings page.
        const Strings &t = g_choices[s.language].strings;
        MenuText m;
        if (sub == kShared) {
          // fnxf_xiii_2 (2026-12-02): the Shared graphics settings page: Anti-aliasing and Upscaler, for both modes. The
          // Upscaler row no longer follows one mode's resolution (Off / Bilinear where that mode would not enlarge the
          // picture: note_up_720, note_up_hi, note_up_tv, note_up_down_tv and bilinear are not shown any more); its
          // note says where it is used.
          m.title = t.shared;
          m.rows.push_back({t.aa, s.aa == 0 ? t.off : kAa[s.aa], true});
          m.rows.push_back({t.upscaler, s.aa == kAaFsr3 ? kAa[kAaFsr3] : kUpscalers[s.upscaler == 2 ? 2 : 1],
                            s.aa != kAaFsr3});
        } else {
          const Profile &p = s.mode[sub];
          m.title = sub == kDocked ? t.docked : t.handheld;
          m.rows.push_back({t.interval, IntervalText(t, p.interval), true});
          m.rows.push_back({t.resolution, kResolutions[p.resolution], true});
          // fnxf_xiii_2 (2026-11-07): off, or the range from its lowest height (2026-11-08).
          m.rows.push_back({t.dynres, p.dynres ? std::to_string(p.dynres) + "% \xE2\x80\x93 100%" : std::string(t.off), true});
        }
        m.selected = sub_selected;
        switch (SubRowAt(sub, sub_selected)) {
        case kSubInterval: m.note = t.note_interval; break;
        case kSubResolution: {
          const Profile &p = s.mode[sub];
          m.note = p.resolution == 3 ? t.note_res_1080 : p.resolution == 2 ? t.note_res_900
                   : p.resolution ? t.note_res_720 : t.note_res_576;
          break;
        }
        case kSubAa: m.note = s.aa == 0 ? t.note_aa_off : s.aa == kAaFsr3 ? t.note_aa_fsr3 : t.note_aa_msaa; break;
        case kSubUpscaler:
          m.note = s.aa == kAaFsr3 ? t.note_up_fsr3 : s.upscaler == 2 ? t.note_up_fsr1 : t.note_up_lanczos;
          break;
        case kSubDynres: m.note = t.note_dynres; break;
        default: break;
        }
        m.footer = t.sub_footer;
        u32 stride = 0;
        auto *pixels = static_cast<uint32_t *>(framebufferBegin(&fb, &stride));
        screen.DrawMenu(pixels, stride / 4, m);
        sfb.End();
        drawn++;
      } else if (have_fb && drawn < 2 && level > 0) {
        const Choice &c = g_choices[s.language];
        const AchStrings &a = c.ach;
        MenuText m;
        m.plain = true;
        m.arrows = false;
        uint32_t points = 0, all_points = 0;
        for (const AchEntry &e : g_ach.list) {
          all_points += e.gamerscore;
          if (g_ach.unlocked.count(e.id))
            points += e.gamerscore;
        }
        const std::string count = std::to_string(g_ach.unlocked.size()) + " / " + std::to_string(g_ach.list.size()) +
                                  "  (" + std::to_string(points) + " / " + std::to_string(all_points) + "G)";
        if (level == 1) {
          m.title = a.title;
          m.rows.push_back({a.unlocked, g_ach.list.empty() ? "" : count, true});
          m.rows.push_back({a.all, g_ach.list.empty() ? "" : std::to_string(g_ach.list.size()), true});
          m.selected = page_selected;
          m.note = g_ach.list.empty() ? a.no_data : page_selected ? a.note_all : a.note_unlocked;
          m.footer = a.footer_page;
        } else {
          m.title = std::string(list_all ? a.all : a.unlocked) + (g_ach.list.empty() ? "" : "  \xC2\xB7  " + count);
          std::vector<const AchEntry *> shown;
          for (const AchEntry &e : g_ach.list)
            if (list_all || g_ach.unlocked.count(e.id))
              shown.push_back(&e);
          // 15 rows at a time, the selected one kept in view.
          constexpr int kVisible = 15;
          const int n = int(shown.size());
          const int first = std::clamp(list_selected - kVisible / 2, 0, std::max(n - kVisible, 0));
          for (int i = first; i < std::min(n, first + kVisible); i++) {
            const AchEntry &e = *shown[i];
            auto when = g_ach.unlocked.find(e.id);
            const bool got = when != g_ach.unlocked.end();
            std::string value = std::to_string(e.gamerscore) + "G";
            const std::string date = got ? UnlockDate(when->second, a.date) : std::string();
            if (!date.empty())
              value += "     " + date;  // fnxf_xiii_2 (2026-10-28): when it was unlocked
            m.rows.push_back({AchText(e, c, "label", "label"), value, got});
          }
          m.selected = list_selected - first;
          if (n == 0) {
            m.note = g_ach.list.empty() ? a.no_data : a.none;
          } else {
            const AchEntry &e = *shown[list_selected];
            std::string note = g_ach.unlocked.count(e.id) ? "" : AchText(e, c, "locked", "unachieved_description");
            m.note = note.empty() ? AchText(e, c, "description", "description") : note;
          }
          m.footer = a.footer_list;
        }
        u32 stride = 0;
        auto *pixels = static_cast<uint32_t *>(framebufferBegin(&fb, &stride));
        screen.DrawMenu(pixels, stride / 4, m);
        sfb.End();
        drawn++;
      } else if (have_fb && drawn < 2) {
        const Strings &t = g_choices[s.language].strings;
        MenuText m;
        m.title = t.title;
        m.rows.push_back({t.language, g_choices[s.language].name, true});
        m.rows.push_back({t.handheld, "", true});  // fnxf_xiii_2 (2026-11-07)
        m.rows.push_back({t.docked, "", true});
        m.rows.push_back({t.shared, "", true});  // fnxf_xiii_2 (2026-12-02)
        m.rows.push_back({g_choices[s.language].ach.row, "", true});  // fnxf_xiii_2 (2026-10-28)
        m.rows.push_back({g_choices[s.language].dbg.row, "", true});  // fnxf_xiii_2 (2026-12-05)
        m.rows.push_back({t.reset, "", true});
        m.rows.push_back({t.start, "", true});
        m.selected = selected;
        switch (selected) {
        case kRowLanguage: m.note = t.note_language; break;
        case kRowHandheld:
          m.note = std::string(t.note_handheld) + (docked_now == kHandheld ? t.current : "");
          break;
        case kRowDocked:
          m.note = std::string(t.note_docked) + (docked_now == kDocked ? t.current : "");
          break;
        case kRowShared: m.note = t.note_shared; break;  // fnxf_xiii_2 (2026-12-02)
        case kRowAchievements: m.note = g_choices[s.language].ach.note_row; break;
        case kRowDebug: m.note = g_choices[s.language].dbg.note_row; break;  // fnxf_xiii_2 (2026-12-05)
        case kRowReset: m.note = t.note_reset; break;
        default: m.note = t.note_start; break;
        }
        m.footer = t.footer;
        u32 stride = 0;
        auto *pixels = static_cast<uint32_t *>(framebufferBegin(&fb, &stride));
        screen.DrawMenu(pixels, stride / 4, m);
        sfb.End();
        drawn++;
      } else if (dbg != kDbgChecking) {  // fnxf_xiii_2 (2026-12-05): no sleep between the check's steps
        svcSleepThread(16'000'000);
      }
    }
    sfb.Close();
    if (keep_going && opt_changed)  // fnxf_xiii_2 (2026-12-05): + on a page of options
      SaveOptions(kOptionPages[opt_page]);
  }
  if (pl)
    plExit();
  return keep_going;
}

}  // namespace

bool ScreenWants1080p() {
  const int32_t mode = REXCVAR_GET(fnxf_xiii_2_diag_output);
  if (mode == 1)
    return false;
  if (mode == 2)
    return true;
  static bool asked = false, last = false;
  static u64 asked_at = 0;
  const u64 now = armGetSystemTick();
  if (asked && now - asked_at < armGetSystemTickFreq() / 2)
    return last;
  asked = true;
  asked_at = now;
  const bool real_docked = appletGetOperationMode() == AppletOperationMode_Console;
  const bool docked = rex::ui::switch_saltynx::BaseMode(real_docked);
  bool v = false;
  if (docked) {
    // As the game's output (graphics_options.cpp DisplayIs1080p): the display resolution when really docked;
    // Reverse-NX's "docked" in hand: 1920x1080.
    s32 w = 0, h = 0;
    v = !real_docked || R_FAILED(appletGetDefaultDisplayResolution(&w, &h)) || w <= 0 || w >= 1920;
  }
  if (v != last)
    REXLOG_INFO("[menu] screen {}", v ? "1920x1080" : "1280x720");
  last = v;
  return v;
}

// fnxf_xiii_2 (2026-11-08): the size the status monitor shows (its RES row), which starts at 1280x720 until the renderer
// presents: the menu's own framebuffer while it is up.
extern "C" void RexSwitchPerfResolution(unsigned w, unsigned h);  // sdk/src/ui/switch_perf.cpp

bool ScreenFramebuffer::Open(bool want_1080p) {
  Close();
  NWindow *win = nwindowGetDefault();
  const u32 w = want_1080p ? 1920 : 1280, h = want_1080p ? 1080 : 720;
  // fnxf_xiii_2 (2026-11-19): a window whose buffers were released (a framebuffer closed before: the settings menu's,
  // then the pre-pass screen's) has format 0 from libnx's disconnect, not the ~0 a new window has, so the next
  // framebuffer's buffers were given format 0 instead of their own (nwindowConfigureBuffer sets it only from ~0).
  if (!win->slots_configured && win->format == 0)
    win->format = ~0U;
  nwindowSetDimensions(win, w, h);
  open = R_SUCCEEDED(framebufferCreate(&fb, win, w, h, PIXEL_FORMAT_RGBA_8888, 2));
  if (open && R_FAILED(framebufferMakeLinear(&fb))) {
    framebufferClose(&fb);
    open = false;
  }
  hd = open && want_1080p;
  if (open)
    RexSwitchPerfResolution(w, h);
  return open;
}

bool ScreenFramebuffer::End() {
  if (!open)
    return false;
  NWindow *win = nwindowGetDefault();
  if (win->cur_slot < 0 || win->cur_slot >= s32(fb.num_fbs)) {
    static int logged = 0;
    if (logged++ < 4)
      REXLOG_WARN("[menu] the screen's frame is not shown: the window holds no buffer of ours (slot {}, slots configured "
                  "{:#x}, requested {:#x}, connected {}, {}x{}, format {:#x}; the framebuffer {} buffers of {} bytes)",
                  win->cur_slot, uint64_t(win->slots_configured), uint64_t(win->slots_requested), win->is_connected,
                  win->width, win->height, win->format, fb.num_fbs, fb.fb_size);
    return false;
  }
  framebufferEnd(&fb);
  return true;
}

void ScreenFramebuffer::Close() {
  if (open)
    framebufferClose(&fb);
  open = false;
  fb = Framebuffer{};
  nwindowSetDimensions(nwindowGetDefault(), 1280, 720);  // as the window was made (display_sync.cpp)
}

// fnxf_xiii_2 (2026-11-01): the Language row's choice for the console's own language, for a first start (no settings file):
// a language pack named by the language's code ("ru" for lang/ru.zip), else the game's language of that code, else
// English. The console's languages without either (Japanese, Chinese, Korean, Dutch, Portuguese, Russian with no pack)
// fall back to English.
static int SystemLanguageChoice() {
  u64 code = 0;
  if (R_FAILED(setInitialize()))
    return 0;
  const bool ok = R_SUCCEEDED(setGetSystemLanguage(&code));
  setExit();
  if (!ok)
    return 0;
  char tag[9] = {};
  std::memcpy(tag, &code, 8);  // "en-US", "fr", "es-419", ...
  std::string lang(tag);
  lang = lang.substr(0, lang.find('-'));
  // The code as it is, not libnx's SetLanguage list: a language a later system adds ("pl") finds its pack too.
  auto lower = [](std::string v) {
    for (char &ch : v)
      ch = char(std::tolower(static_cast<unsigned char>(ch)));
    return v;
  };
  lang = lower(lang);
  static constexpr struct { const char *code, *key; } kCodes[] = {
      {"en", "english"}, {"de", "german"}, {"fr", "french"}, {"es", "spanish"}, {"it", "italian"}};
  int found = 0;
  for (int i = 0; i < int(g_choices.size()); i++)
    if (!g_choices[i].pack.empty() && lower(g_choices[i].pack) == lang)
      found = i;
  if (!found)
    for (const auto &c : kCodes)
      if (lang == c.code)
        for (int i = 0; i < int(g_choices.size()); i++)
          if (g_choices[i].pack.empty() && g_choices[i].key == c.key)
            found = i;
  REXLOG_INFO("[menu] console language {}: {}", tag, g_choices[found].key);
  return found;
}

void RunBootMenu(const std::filesystem::path &user_data_root) {
  g_user_root = user_data_root;  // fnxf_xiii_2 (2026-10-28): the achievement lists
  BuildChoices();  // fnxf_xiii_2 (2026-10-25): with the language packs
  Settings s;
  const bool have_file = Load(s);
  if (!have_file)
    s.language = SystemLanguageChoice();  // fnxf_xiii_2 (2026-11-01)
  // A held at start: watched for 0.5 s (single player: one controller).
  padConfigureInput(1, HidNpadStyleSet_NpadStandard);
  PadState pad;
  padInitializeDefault(&pad);
  bool held = false;
  const u64 start = armGetSystemTick(), window = armGetSystemTickFreq() / 2;
  while (!held && armGetSystemTick() - start < window) {
    padUpdate(&pad);
    held = padGetButtons(&pad) & HidNpadButton_A;
    if (!held)
      svcSleepThread(10'000'000);
  }
  REXLOG_INFO("[menu] A {} at start", held ? "held" : "not held");
  if (!have_file || held || REXCVAR_GET(fnxf_xiii_2_diag_boot_menu)) {
    REXLOG_INFO("[menu] {}", have_file ? "opened (A held at start)" : "first start: no settings file");
    if (!ShowMenu(s, pad)) {
      REXLOG_INFO("[menu] closed from HOME");
      ExitBeforeGame();
    }
    Save(s);
  }
  Apply(s);
  // fnxf_xiii_2 (2026-12-02): what the menu read goes with it: the choices and their texts, the packs' language.ini
  // (g_packs: every pack's [port] texts), the achievement lists, the user folder's name. They stayed in the heap for
  // the whole run, shown or not (session 149's map: a pack's texts still in use at 6.6 MB before the common pool).
  // Nothing reads them after Apply: BootMenuFsr3Modes answers from a number.
  std::vector<Choice>().swap(g_choices);
  std::vector<fnxf_xiii_2::LangPack>().swap(g_packs);
  {
    AchData none;
    std::swap(g_ach, none);
    std::filesystem::path no_root;
    g_user_root.swap(no_root);
  }
}

// fnxf_xiii_2 (2026-11-21): boot_menu_switch.h.
int BootMenuFsr3Modes() { return g_fsr3_modes; }

}  // namespace renut::nxs
