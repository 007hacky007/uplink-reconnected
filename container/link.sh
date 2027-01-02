#!/bin/bash
# Links the game. /objects holds the compiled game and its libraries, and for a test the
# driver that clicks, see modtools/drive.py. The arguments name the libraries of the system.
set -eu
driver=()
if [ -f /objects/driver.cpp ]; then
  g++-7 -w -c /objects/driver.cpp -o /tmp/driver.o
  driver=(-Wl,--wrap=SDL_PollEvent -Wl,--wrap=SDL_GetMouseState -Wl,--wrap=SDL_GL_SwapBuffers -Wl,--wrap=SDL_ListModes -Wl,--wrap=SDL_GetModState
    -Wl,--wrap=_Z11GciDrawTextiiPKci /tmp/driver.o)
fi
g++-7 -Wl,--no-demangle "${driver[@]}" /objects/game/*.o /objects/libraries/*.o -o /out/linked \
  "${@/#/-l}"
