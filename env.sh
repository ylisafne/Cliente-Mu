# Carga el entorno de build web en Git Bash:  source /c/dev/Cliente-Mu/env.sh
export EMSDK=C:/dev/tools/emsdk
export EM_CONFIG=C:/dev/tools/emsdk/.emscripten
export PATH="/c/dev/tools/emsdk:/c/dev/tools/emsdk/upstream/emscripten:/c/dev/tools/buildenv/Scripts:$PATH"
for d in /c/dev/tools/emsdk/node/*/bin /c/dev/tools/emsdk/python/*; do [ -d "$d" ] && PATH="$d:$PATH"; done
export PATH
