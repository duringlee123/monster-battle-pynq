# read by every script: ROOT, and the four settings in paths.txt
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; W="$(cygpath -m "$ROOT")"
[ -f "$ROOT/paths.txt" ] || { echo "先把 paths.example.txt 复制成 paths.txt，改成自己电脑上的路径"; exit 1; }
while IFS='=' read -r k v || [ -n "$k" ]; do v="${v%$'\r'}"; case "$k" in VIVADO|SDK|PYTHON|PORT) printf -v "$k" '%s' "$v";; esac; done < "$ROOT/paths.txt"
ARM="$SDK/gnu/aarch32/nt/gcc-arm-none-eabi/bin/arm-none-eabi"; B="$ROOT/build"; mkdir -p "$B/obj"; export PYTHONUTF8=1
need(){ [ -e "$1" ] || { echo "找不到 $1，$2"; exit 1; }; }
# the debug server that loads programs onto the board; started once and left running
server(){ netstat -ano | grep -q "127.0.0.1:43121.*LISTENING" || { need "$SDK/bin/hw_server.bat" "检查 paths.txt 里的 SDK"; "$SDK/bin/hw_server.bat" -s tcp:127.0.0.1:43121 > /dev/null 2>&1 & sleep 5; }; }
