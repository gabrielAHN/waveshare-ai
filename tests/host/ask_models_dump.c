/* Helper for ask_contract_test.py: decode a WBM1 frame file with the firmware decoder and print one
 * "bot|name|argument" line per model (exit 1 when the firmware would refuse the frame). */
#include <stdio.h>
#include "ask_prefs.h"

int main(int argc, char **argv) {
  static unsigned char frame[ASK_MODELS_FRAME_SIZE + 8];
  ask_models m;
  if (argc != 2) return 2;
  FILE *f = fopen(argv[1], "rb");
  if (!f) return 2;
  size_t n = fread(frame, 1, sizeof frame, f);
  fclose(f);
  if (!ask_models_decode(&m, frame, n)) return 1;
  for (int i = 0; i < m.count; i++)
    for (int k = 0; k < m.b[i].n; k++) printf("%s|%s|%s\n", m.b[i].id, m.b[i].m[k].name, m.b[i].m[k].arg);
  return 0;
}
