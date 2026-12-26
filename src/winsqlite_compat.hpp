#pragma once

#ifdef __MINGW32__
using sqlite3_filename = const char*;
#endif