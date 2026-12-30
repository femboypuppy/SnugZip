// Version.h : reads version numbers, to tell when a newer SnugZip is out (Windows and Linux)

#ifndef SNUGZIP_INC_VERSION_H
#define SNUGZIP_INC_VERSION_H

#include <string.h>

#include "SnugZip.h"

/* GitHub forwards this address to ".../releases/tag/v1.2.0". So no interface with a limit
   of requests is needed, and nothing but the name of the program is sent */
#define SNUG_LATEST_URL SNUG_URL "/releases/latest"

namespace NSnug {

const unsigned kThisVersion = (SNUG_VER_MAJOR << 16) | (SNUG_VER_MINOR << 8) | SNUG_VER_PATCH;

// "1.2.0" or "v1.2.0" as one number that can be compared. 0, if it's something else
inline unsigned ParseVersion(const char *s)
{
  if (*s == 'v')
    s++;
  unsigned version = 0;
  for (int part = 0; part < 3; part++)
  {
    if (part != 0 && *s++ != '.')
      return 0;
    unsigned n = 0, digits = 0;
    for (; *s >= '0' && *s <= '9' && n < 256; s++, digits++)
      n = n * 10 + (unsigned)(*s - '0');
    if (digits == 0 || n > 255)
      return 0;
    version = (version << 8) | n;
  }
  return *s == 0 ? version : 0;
}

// the version in the address that SNUG_LATEST_URL forwards to
inline unsigned VersionFromUrl(const char *url)
{
  const char *p = strstr(url, "/releases/tag/");
  return p ? ParseVersion(p + 14) : 0;
}

}

#endif
