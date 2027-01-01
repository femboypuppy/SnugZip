// SnugSettings.h : the settings that upstream 7-Zip doesn't have

#ifndef SNUGZIP_INC_SNUG_SETTINGS_H
#define SNUGZIP_INC_SNUG_SETTINGS_H

namespace NSnug {

struct CSnugSettings
{
  unsigned Theme;         // ETheme
  unsigned SizeUnit;      // ESizeUnit
  unsigned PackSizeUnit;  // ESizeUnit
  unsigned Updates;       // 1: tell about new versions
  unsigned Accent;        // highlight color: 0 - none chosen, 1..kNumAccents

  void Load();
  void Save() const;
};

}

#endif
