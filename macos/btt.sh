# Sourced by macos/build.sh and the audio-tap probe: compiles the vendored BTT (third_party/btt) for one architecture.
BTT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../third_party/btt" && pwd)"
compile_btt() {  # arch, output dir; prints the object paths
    local arch="$1" out="$2" f
    for f in "$BTT_DIR"/src/*.c; do
        clang -c -O2 -w -target "$arch-apple-macos$MIN_MACOS" "$f" -o "$out/btt_$(basename "$f" .c)_$arch.o"
        echo "$out/btt_$(basename "$f" .c)_$arch.o"
    done
}
