#ifndef SOF_BAND_H
#define SOF_BAND_H
#include <stdint.h>
#define SOF_BAND_COUNT 5
static const struct {const char *instrument,*name;uint32_t resident;} sof_band_defaults[SOF_BAND_COUNT]={
 {"Lute","Valory",218342694u},{"Flute","Hannah Reed",3865858997u},{"Handpan","Hugo Vanderhall",210448717u},
 {"Hand drum","Marianne Reed",1551167056u},{"Harp","Lady Leclair",3159593666u}
};
#endif
