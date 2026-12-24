#include <stdio.h>
#include <stdlib.h>
#include "fastutf8.h"

// This is a specified number of code points.
#define SIZE 10

// This cross-platform file open macro works for *nix and Windows systems.
#if defined(_WIN32)
#include <wchar.h>
#define XFOPEN(path, mode) _wfopen(L##path, L##mode)
#else
#define XFOPEN(path, mode) fopen(path, mode)
#endif

// This code copies a file if it begins with the specified code points.
int main(void)
{
  uint8_t *pat = (uint8_t *) "привет мир";
  uint8_t *buf = NULL;
  uint8_t *str = NULL;
  size_t sizeRead = 0;
  long lenFile;
  FILE *f1;
  FILE *f2;

  f1 = XFOPEN("/tmp/вход", "r");
  f2 = XFOPEN("/tmp/выход", "w");

  if (f1 && f2) {
    // Determine the size (in bytes) of the file to be copied, and allocate a 
    // buffer sufficient for it.
    if (0 == fseek(f1, 0, SEEK_END)) {
      lenFile = ftell(f1);

      if (lenFile > 0) {
        buf = (uint8_t *) malloc(((size_t) lenFile) + 1);
      }

       fseek(f1, 0, SEEK_SET);  // Reset the file pointer.
    }

    // Load the inbound content into the buffer.
    if (buf) {
      sizeRead = fread(buf, sizeof(uint8_t), lenFile, f1);
    }

    if (sizeRead > 0) {
      // Do the first SIZE code points match the specified pattern?
      if (LenCompareUtf8(buf, pat, SIZE)) {
        // There's a match: allocate an output buffer.
        str = (uint8_t *) malloc(sizeRead + 1);

        // Copy the inbound content, plus a newline code point, into an 
        // outbound buffer, and write the outbound content to disk.
        if (str) {
           sprintf((char *) str, "%s\n", buf);
           fwrite(str, 1, sizeRead, f2);
           free(str);
        }
      }
    }

    if (buf) {
      free(buf);
    }

    fclose(f1);
    fclose(f2);
  }

  exit(0);
}