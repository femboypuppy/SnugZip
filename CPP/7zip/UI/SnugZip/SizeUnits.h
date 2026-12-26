// SizeUnits.h : display units of the "Size" and "Packed Size" columns

#ifndef SNUGZIP_INC_SIZE_UNITS_H
#define SNUGZIP_INC_SIZE_UNITS_H

namespace NSnug {

enum ESizeUnit
{
  kUnit_Bytes,
  kUnit_Auto,
  kUnit_KB,
  kUnit_MB,
  kUnit_GB,
  kUnit_TB,
  kUnit_Count
};

const unsigned kSizeStringMax = 32;

/* dest receives up to kSizeStringMax characters, including the terminator.
   unit is not kUnit_Bytes: the caller keeps upstream's own byte format for that case. */
void FormatSize(unsigned long long size, unsigned unit, wchar_t decimalPoint, wchar_t *dest);

}

#endif
