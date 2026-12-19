// ======================================================================
// \title  TableGenerator.c
// \brief  Generates the lookup table used by Crc16.cpp
//
// Build and run on a development host, then paste the output into Crc16.cpp:
//   cc -o TableGenerator TableGenerator.c && ./TableGenerator
// ======================================================================

#include <stdint.h>
#include <stdio.h>

int main(void) {
    const uint16_t polynomial = 0x1021;

    printf("static const U16 crc16_ccitt_false_lookup[256] = {");
    for (uint32_t i = 0; i < 0x100; i++) {
        uint16_t crc = (uint16_t)(i << 8);
        for (uint32_t j = 0; j < 8; j++) {
            crc = (uint16_t)((crc << 1) ^ (((crc & 0x8000) != 0) ? polynomial : 0));
        }
        if (i % 8 == 0) {
            printf("\n   ");
        }
        printf(" 0x%04X,", crc);
    }
    printf("\n};\n");
    return 0;
}
