// The flat game's native resolution (src\common\native_resolution.h says why): makes the flat game per-monitor DPI-aware, so
// on a scaled display Elite's window and back buffer are the panel's own size.
#pragma once

namespace edvr {

// DllMain, under the loader lock, in the game process only: swaps the executable's import slots for the user32 calls
// Elite measures the screen with, and CreateWindowExW, for hooks that run ED-UP's start-up (and so the call below)
// before Windows answers the first of them. Pointer swaps only: no config, log or load.
void nativeResolutionInstallEarly();

// DllMain's detach: puts back every slot that still holds our hook.
void nativeResolutionUninstallEarly();

// Once, from ED-UP's start-up (initOnceCallback), after the settings and the profile are read and the log is open.
// That start-up runs at the first hooked screen query or the first d3d11 call, whichever comes first. Windows fixes a
// window's awareness when the window is made, so the line says how many windows the game already had.
void nativeResolutionStartup();

// Once, at the first frame the game's window is looked at (vr_display_observer.cpp): that window's own awareness and
// DPI, which say whether the startup call came in time.
void nativeResolutionNoteWindow(void* hwnd);

}  // namespace edvr
