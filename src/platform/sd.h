// The PicoCalc's microSD slot (SPI mode), with FatFs on top.
#ifndef SD_H_
#define SD_H_

#include <stdbool.h>

// Initialise the card and mount its FAT filesystem as the default drive.
// Cheap once mounted; tries again after a failure (e.g. no card inserted).
bool sd_mount(void);

#endif
