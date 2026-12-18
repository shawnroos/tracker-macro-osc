/* Decodes a Polyend synth .patch with the firmware's own nanopb schema (Patch.pb.c) and
 * prints it as lines:  type <id> | param <i> <has> <value> | sample <i> <path> |
 * macro <i> "<name>" <bipolar> <count> | mod <macro> <j> <paramId> <amount>
 * Exit 1 when pb_decode rejects the file. */
#include <stdio.h>
#include <stdlib.h>
#include <pb_decode.h>
#include "source/patch/Patch.pb.h"

int main(int argc, char** argv)
{
    if (argc != 2) { fprintf(stderr, "usage: patch_decode file.patch\n"); return 2; }
    FILE* f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 2; }
    static unsigned char buf[1 << 16];
    size_t n = fread(buf, 1, sizeof buf, f);
    fclose(f);
    polysynth_Patch p = polysynth_Patch_init_zero;
    pb_istream_t s = pb_istream_from_buffer(buf, n);
    if (!pb_decode(&s, polysynth_Patch_fields, &p))
    {
        fprintf(stderr, "decode failed: %s\n", PB_GET_ERROR(&s));
        return 1;
    }
    printf("type %d\n", (int)p.instrumentTypeId);
    for (pb_size_t i = 0; i < p.params_count; ++i)
        printf("param %u %d %.9g\n", (unsigned)i, p.params[i].has_value ? 1 : 0, p.params[i].value);
    for (int i = 0; i < 4; ++i)
        if (p.samples[i].filePath[0]) printf("sample %d %s\n", i, p.samples[i].filePath);
    for (int m = 0; m < 8; ++m)
    {
        printf("macro %d \"%s\" %d %d\n", m, p.macros[m].name, p.macros[m].bipolar ? 1 : 0, (int)p.macros[m].modifiersCount);
        for (int j = 0; j < p.macros[m].modifiersCount && j < 6; ++j)
            printf("mod %d %d %d %.9g\n", m, j, (int)p.macros[m].modifiers[j].paramId, p.macros[m].modifiers[j].amount);
    }
    pb_release(polysynth_Patch_fields, &p);
    return 0;
}
