# builds the two small Windows files of the window program (needs gcc for Windows, e.g. MSYS2 ucrt64; only after changing the C code)
cd "$(dirname "$0")"; mkdir -p window/bin
gcc -O3 -mavx2 -static -Wall -I. -o window/bin/monster2_pc.exe game2.c rules2.c think2.c think2_vec.c solve2.c && gcc -O2 -Wall -shared -static -o window/bin/mixer.dll window/mixer.c -lwinmm && ls -l window/bin
