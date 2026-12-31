// The dialogs that ask for a file or a folder. The system's (SDL_dialog.h), which is made for a mouse, and in its place the
// launcher's own (file_picker.cpp), made for a controller, when it is asked for with one and in Steam's Game Mode or Big
// Picture; also where the system has no dialog to show.

#pragma once

#include <SDL3/SDL_dialog.h>

namespace launcher {

// As SDL's: called on the main thread, answered once through `callback` (maybe from another thread, no paths when
// cancelled), the filters kept by the caller until then. The launcher's own gives one folder even for `many`.
void ShowOpenFolderDialog(SDL_DialogFileCallback callback, void* userdata, SDL_Window* window, const char* folder,
                          bool many);
void ShowOpenFileDialog(SDL_DialogFileCallback callback, void* userdata, SDL_Window* window,
                        const SDL_DialogFileFilter* filters, int count, const char* folder, bool many);
// The launcher's own is asked for or shown (App::FilePickerWindow draws it).
bool FilePickerOpen();
// Before each frame: whether the player's last input was a controller's.
void SetFilePickerController(bool used);

}  // namespace launcher
