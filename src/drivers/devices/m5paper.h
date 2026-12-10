#ifndef _M5PAPER_H
#define _M5PAPER_H

#ifndef M5PAPER_DISPLAY
#define M5PAPER_DISPLAY
#endif

// M5Paper has no simple GPIO buttons wired like CYD; leave buttons undefined.
// (Touch/side controls can be added later.)
#ifndef LED_PIN
#define LED_PIN -1
#endif

#endif
