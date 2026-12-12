// Settings.h : game options added by palparepa's remake, kept in Decker.ini
//
// LINUX: new file. Options that are not part of a saved game.
#if !defined(SETTINGS_H)
#define SETTINGS_H

extern BOOL g_bHardDifficulty;		// Original ICE count bug fixed: more ICE per node
extern BOOL g_bViewIceAfterAnalysis;	// Open "View ICE" after a successful analysis
extern int g_nSoundVolume;			// 0..100

void LoadSettings();
void SaveSettings();
void ApplySoundVolume();

#endif
