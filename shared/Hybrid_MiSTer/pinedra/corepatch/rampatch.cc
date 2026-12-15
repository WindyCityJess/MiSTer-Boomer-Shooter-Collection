// rampatch model in.rbf out.rbf x y values.txt: the 256 rows of one M10K (stored 40-bit values, hex, one a line)
// replaced in a bitstream that is otherwise kept bit for bit (the library reads and writes every configuration bit).
#include "cyclonev.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
int main(int argc, char **argv)
{
  if(argc != 7) { fprintf(stderr, "usage: rampatch model in.rbf out.rbf x y values.txt\n"); return 1; }
  auto model = mistral::CycloneV::get_model(argv[1]);
  if(!model) { fprintf(stderr, "model %s unsupported\n", argv[1]); return 1; }
  FILE *f = fopen(argv[2], "rb"); if(!f) { perror(argv[2]); return 1; }
  fseek(f, 0, SEEK_END); long size = ftell(f); fseek(f, 0, SEEK_SET);
  std::vector<uint8_t> in(size);
  if(fread(in.data(), 1, size, f) != (size_t)size) { fprintf(stderr, "short read\n"); return 1; }
  fclose(f);
  model->rbf_load(in.data(), size);
  mistral::CycloneV::xycoords pos(atoi(argv[4]), atoi(argv[5]));
  FILE *v = fopen(argv[6], "r"); if(!v) { perror(argv[6]); return 1; }
  int n = 0;
  for(int row = 0; row != 256; row++) {
    unsigned long long val;
    if(fscanf(v, "%llx", &val) != 1) { fprintf(stderr, "values: row %d missing\n", row); return 1; }
    if(!model->bmux_r_set(mistral::CycloneV::M10K, pos, mistral::CycloneV::RAM, row, (uint64_t)val)) { fprintf(stderr, "row %d not set\n", row); return 1; }
    n++;
  }
  fclose(v);
  std::vector<uint8_t> out;
  model->rbf_save(out);
  f = fopen(argv[3], "wb"); fwrite(out.data(), 1, out.size(), f); fclose(f);
  printf("%d rows set, %zu bytes written\n", n, out.size());
  return 0;
}
