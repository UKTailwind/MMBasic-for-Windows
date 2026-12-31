/* (the Wi-Fi's countries: Windows sees to it) */
#ifndef CYW43_COUNTRY
#define CYW43_COUNTRY(A, B, REV) ((unsigned char)(A) | ((unsigned char)(B) << 8) | ((REV) << 16))
#define CYW43_COUNTRY_WORLDWIDE CYW43_COUNTRY('X', 'X', 0)
#endif
