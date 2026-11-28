// Preview 30 audio choices for the original engine. GPL-2.0-or-later.
#ifndef ARMAGETRON_RCLASSICAUDIO_H
#define ARMAGETRON_RCLASSICAUDIO_H
class uMenu;
class uMenuItem;
#if defined(AA_LIGHT_EDITION) && !defined(DEDICATED)
bool sr_ClassicModernAudio();
void sr_ClassicSetSoundStyle(int style); // 0: preview 30, 1: original 0.2.9.3.1
int sr_ClassicSoundMode(); // 0: modern, 1: legacy, 2: off
void sr_ClassicSetSoundMode(int mode);
uMenuItem* sr_ClassicSoundItem(uMenu* menu);
const char* sr_ClassicModernSample(const char* original);
void se_ClassicPreloadAudio();
void sr_ClassicMenuSound(bool activate);
void sr_ClassicDeathSound();
void sr_ClassicStopDeathSounds();
#ifdef AA_TEST_DRIVER
void aaTestClassicAudio();
#endif
#endif
#endif
