// Settings.cpp : game options added by palparepa's remake, kept in Decker.ini
//
// LINUX: new file.
#include "StdAfx.h"
#include "Settings.h"
#include "DeckerSound.h"

BOOL g_bHardDifficulty = FALSE;
BOOL g_bViewIceAfterAnalysis = TRUE;
int g_nSoundVolume = 100;

static const char *s_szIni = ".\\Decker.ini";

void LoadSettings()
{
	g_bHardDifficulty = GetPrivateProfileInt("Options", "HardDifficulty", 0, s_szIni) != 0;
	g_bViewIceAfterAnalysis = GetPrivateProfileInt("Options", "ViewIceAfterAnalysis", 1, s_szIni) != 0;
	g_bSound = GetPrivateProfileInt("Options", "SoundEffects", 1, s_szIni) != 0;
	g_nSoundVolume = GetPrivateProfileInt("Options", "SoundVolume", 100, s_szIni);
	if (g_nSoundVolume < 0) g_nSoundVolume = 0;
	if (g_nSoundVolume > 100) g_nSoundVolume = 100;
	ApplySoundVolume();
}

void SaveSettings()
{
	CString szTmp;
	WritePrivateProfileString("Options", "HardDifficulty", g_bHardDifficulty ? "1" : "0", s_szIni);
	WritePrivateProfileString("Options", "ViewIceAfterAnalysis", g_bViewIceAfterAnalysis ? "1" : "0", s_szIni);
	WritePrivateProfileString("Options", "SoundEffects", g_bSound ? "1" : "0", s_szIni);
	szTmp.Format("%d", g_nSoundVolume);
	WritePrivateProfileString("Options", "SoundVolume", szTmp, s_szIni);
}

void ApplySoundVolume()
{
	DWORD dwLevel = (DWORD)(0xFFFF * g_nSoundVolume / 100);
	waveOutSetVolume(NULL, dwLevel | (dwLevel << 16));
}
