#ifndef CTUFF_PLATFORM_H
#define CTUFF_PLATFORM_H

#ifdef _WIN32
#    define CTUFF_PATH_SEP "\\"
#    define CTUFF_EXE_SUFFIX ".exe"
#    define CTUFF_STAT_FUNC _stat
#    define CTUFF_STAT_TYPE struct _stat
#else
#    define CTUFF_PATH_SEP "/"
#    define CTUFF_EXE_SUFFIX ""
#    define CTUFF_STAT_FUNC stat
#    define CTUFF_STAT_TYPE struct stat
#endif

#endif
