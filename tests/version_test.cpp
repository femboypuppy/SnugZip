// Self-check for Version.h.   g++ tests/version_test.cpp && ./a.out

#include <stdio.h>

#include "../CPP/7zip/UI/SnugZip/Version.h"

using namespace NSnug;

static int g_Errors = 0;
#define CHECK(x) do { if (!(x)) { printf("FAILED at line %d: %s\n", __LINE__, #x); g_Errors++; } } while (0)

int main()
{
  CHECK(ParseVersion("1.2.0") == 0x010200);
  CHECK(ParseVersion("v1.10.3") == 0x010A03);
  CHECK(ParseVersion("v1.10.0") > ParseVersion("v1.9.9"));
  CHECK(ParseVersion("2.0.0") > ParseVersion("1.255.255"));
  const char * const bad[] = { "", "v", "1.2", "1.2.0.1", "1.2.0-rc1", "1.2.x", "1..0", "1.256.0", "1.99999999999.0" };
  for (unsigned i = 0; i < sizeof(bad) / sizeof(bad[0]); i++)
    CHECK(ParseVersion(bad[i]) == 0);
  CHECK(VersionFromUrl(SNUG_URL "/releases/tag/v1.3.0") == 0x010300);
  CHECK(VersionFromUrl(SNUG_URL "/releases") == 0);
  CHECK(ParseVersion(SNUG_VERSION) == kThisVersion);
  if (g_Errors == 0)
    printf("ok version\n");
  return g_Errors != 0;
}
