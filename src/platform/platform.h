#ifndef CPM_PLATFORM_H
#define CPM_PLATFORM_H

#ifdef _WIN32
#    define CPM_PATH_SEP "\\"
#    define CPM_EXE_SUFFIX ".exe"
#    define CPM_STAT_FUNC _stat
#    define CPM_STAT_TYPE struct _stat
#else
#    define CPM_PATH_SEP "/"
#    define CPM_EXE_SUFFIX ""
#    define CPM_STAT_FUNC stat
#    define CPM_STAT_TYPE struct stat
#endif

#endif
