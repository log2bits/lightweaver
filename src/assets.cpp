#include "assets.h"
#include <SDL3/SDL_filesystem.h>
#include "fatal.h"

std::string assetPath(std::string_view relative) {
    const char* exeDirectory = SDL_GetBasePath(); // SDL owns this, do not free it

    if (!exeDirectory) {
        fatal("SDL_GetBasePath failed, cannot work out where our files are");
    }

    return std::string(exeDirectory) + std::string(relative);
}
