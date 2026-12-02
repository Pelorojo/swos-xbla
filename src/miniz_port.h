/* miniz_port.h - the configuration third_party/miniz is built with (src/miniz_impl.c):
 * raw deflate and CRC-32 in memory for the .XRP writer, nothing else. */
#ifndef MINIZ_PORT_H
#define MINIZ_PORT_H

#define MINIZ_NO_STDIO
#define MINIZ_NO_TIME
#define MINIZ_NO_ARCHIVE_APIS
#define MINIZ_NO_ZLIB_COMPATIBLE_NAMES

#include "../third_party/miniz/miniz.h"

#endif
