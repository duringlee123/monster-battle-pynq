# usage: tb/quick.sh [LANES]      seconds. Compiles the HLS source as an ordinary program and compares it with the plain C version (needs g++)
. "$(dirname "$0")/../env.sh"; L=${1:-1}; I="$VIVADO/include"; O="$W/build/obj"
g++ -O2 -w -DLANES=$L -I"$I" -c "$W/hls/think2_hls.cpp" -o "$O/th$L.o" && g++ -O2 -w -DLANES=$L -I"$I" -I"$W/hls" -c "$W/tb/tb2.cpp" -o "$O/tb$L.o" && g++ "$O/th$L.o" "$O/tb$L.o" -o "$W/build/tb$L.exe" && echo "lanes $L: $("$B/tb$L.exe")"
