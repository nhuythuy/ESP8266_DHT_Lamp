#pragma once
#include <ctype.h>
#include <string.h>

// Reads {"lamp":0} / {"lamp":1}; true, false, "0" and "1" work too.
// Returns 0 or 1, or -1 if the text isn't a lamp command.
// No Arduino code in here, so test/run.sh can check it on the PC.
inline int lampParse(const char *s) {
  const char *p = strstr(s, "\"lamp\"");
  if (!p) return -1;
  p += 6;
  while (isspace((unsigned char)*p)) p++;
  if (*p++ != ':') return -1;
  while (isspace((unsigned char)*p)) p++;
  if (*p == '"') p++;
  int on;
  if (!strncmp(p, "true", 4))       { on = 1; p += 4; }
  else if (!strncmp(p, "false", 5)) { on = 0; p += 5; }
  else if (*p == '1')               { on = 1; p++; }
  else if (*p == '0')               { on = 0; p++; }
  else return -1;
  return (isalnum((unsigned char)*p) || *p == '.') ? -1 : on;  // 10, 0.5 or "1x"
}
