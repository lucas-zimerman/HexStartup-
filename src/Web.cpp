// Browser build only (Emscripten, see web/ and the EMSCRIPTEN part of CMakeLists.txt).
//
// HexStartup waits for keys the desktop way: MT2D_Keyboard_keytouched spins until the SDL event handler sees a key.
// In a browser nothing reaches the page while the code spins, so the link wraps MT2D_SDL_Event_Handler
// (-Wl,--wrap=MT2D_SDL_Event_Handler) and this gives the browser a turn (ASYNCIFY) whenever no key is waiting: the
// key events come in, the canvas is shown, and the blocking code needs no change.
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <MT2D/MT2D_Terminal_Define.h>
#include <MT2D/SDL/MT2D_SDL_Event_Handler.h>

extern "C" {
extern MT2D_SDL_Events MainEvents;

void __real_MT2D_SDL_Event_Handler(void);

void __wrap_MT2D_SDL_Event_Handler(void) {
	__real_MT2D_SDL_Event_Handler();
	if (!MainEvents.Keyboard_Pressed) {
		emscripten_sleep(0);
		__real_MT2D_SDL_Event_Handler();
	}
}
}
#endif
