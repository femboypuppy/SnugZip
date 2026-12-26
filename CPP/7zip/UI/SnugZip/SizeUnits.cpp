// SizeUnits.cpp : no Windows dependency, so tests/size_units_test.cpp can build it alone

#include "StdAfx.h"

#include "SizeUnits.h"

namespace NSnug {

void FormatSize(unsigned long long size, unsigned unit, wchar_t decimalPoint, wchar_t *dest)
{
  static const char kPrefixes[] = "KMGTPE";
  unsigned power = 0; // number of 1024 divisions

  if (unit == kUnit_Auto)
  {
    // 1023.995 and more would be shown as 1024.00, so it moves to the next unit
    for (unsigned long long v = size; v >= 1024 && power < 6; v >>= 10)
      power++;
    if (power != 0 && power < 6
        && (size >> (10 * (power - 1))) >= (1023ull << 10) + 1019)
      power++;
  }
  else
    power = unit - kUnit_KB + 1;

  // hundredths = round(size * 100 / 1024^power), without 64-bit overflow
  unsigned long long whole = size;
  unsigned long long hundredths = 0;
  unsigned numDecimals = 0;
  if (power != 0)
  {
    const unsigned shift = 10 * power;
    whole = size >> shift;
    unsigned long long rem = size & ((1ull << shift) - 1);
    unsigned remShift = shift;
    if (remShift > 50)
    {
      rem >>= remShift - 50;
      remShift = 50;
    }
    hundredths = (rem * 100 + (1ull << (remShift - 1))) >> remShift;
    if (hundredths == 100)
    {
      whole++;
      hundredths = 0;
    }
    if (whole == 0 && hundredths == 0 && size != 0)
      hundredths = 1; // a file that is not empty is never shown as 0.00
    numDecimals = 2;
  }

  wchar_t temp[kSizeStringMax];
  unsigned n = 0;
  if (power != 0)
    temp[n++] = L'B', temp[n++] = (wchar_t)kPrefixes[power - 1];
  else
    temp[n++] = L'B';
  temp[n++] = L' ';
  if (numDecimals != 0)
  {
    temp[n++] = (wchar_t)(L'0' + hundredths % 10);
    temp[n++] = (wchar_t)(L'0' + hundredths / 10);
    temp[n++] = decimalPoint;
  }
  unsigned digits = 0;
  do
  {
    if (digits != 0 && digits % 3 == 0)
      temp[n++] = L' ';
    temp[n++] = (wchar_t)(L'0' + whole % 10);
    whole /= 10;
    digits++;
  }
  while (whole != 0);

  while (n != 0)
    *dest++ = temp[--n];
  *dest = 0;
}

}
