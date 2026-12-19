#ifndef GLIDE_VERSION_H
#define GLIDE_VERSION_H
#define GLIDE_VERSION "2.5"
#define WIDEN_(s) L##s
#define WIDEN(s) WIDEN_(s)
#define VERSION_W WIDEN(GLIDE_VERSION)
#endif
