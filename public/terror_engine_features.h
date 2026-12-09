#pragma once
// Original CS keeps its SDK transport. Terror enables it only with the real SDK library.
#if defined( _PS4 ) && defined( NO_STEAM )
// Native direct networking remains available; this target has no Steam transport SDK.
#define SOURCE_HAS_STEAM_DATAGRAM 0
#elif !defined(TERROR) || defined(TERROR_USE_STEAM_DATAGRAM)
#define SOURCE_HAS_STEAM_DATAGRAM 1
#else
#define SOURCE_HAS_STEAM_DATAGRAM 0
#endif

