// Self-check for SizeUnits.cpp.
//   cl /EHsc tests\size_units_test.cpp      or      g++ tests/size_units_test.cpp && ./a.out

#include <stdio.h>
#include <wchar.h>

#include "../CPP/7zip/UI/SnugZip/SizeUnits.cpp"

static int g_Errors = 0;

static void Check(unsigned long long size, unsigned unit, const wchar_t *expected)
{
  wchar_t s[NSnug::kSizeStringMax];
  NSnug::FormatSize(size, unit, L'.', s);
  if (wcscmp(s, expected) != 0)
  {
    printf("FAILED: %llu unit=%u : '%ls', expected '%ls'\n", size, unit, s, expected);
    g_Errors++;
  }
}

int main()
{
  using namespace NSnug;
  const unsigned long long kMax = ~0ull;

  Check(0, kUnit_Auto, L"0 B");
  Check(1023, kUnit_Auto, L"1 023 B");
  Check(1024, kUnit_Auto, L"1.00 KB");
  Check(1536, kUnit_Auto, L"1.50 KB");
  Check(1048576 - 1, kUnit_Auto, L"1.00 MB");
  Check(1048576 - 6, kUnit_Auto, L"1 023.99 KB");
  Check(1ull << 30, kUnit_Auto, L"1.00 GB");
  Check(5ull << 40, kUnit_Auto, L"5.00 TB");
  Check(kMax, kUnit_Auto, L"16.00 EB");

  Check(0, kUnit_MB, L"0.00 MB");
  Check(1, kUnit_TB, L"0.01 TB");
  Check(1, kUnit_KB, L"0.01 KB");
  Check(1234567890, kUnit_KB, L"1 205 632.71 KB");
  Check(1234567890, kUnit_MB, L"1 177.38 MB");
  Check(1234567890, kUnit_GB, L"1.15 GB");
  Check(kMax, kUnit_KB, L"18 014 398 509 481 984.00 KB");
  Check(kMax, kUnit_TB, L"16 777 216.00 TB");

  printf(g_Errors ? "%d error(s)\n" : "size units: OK\n", g_Errors);
  return g_Errors != 0;
}
