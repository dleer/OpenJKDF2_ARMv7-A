#!/bin/bash
# Validate every resource/shaders/*_v.glsl + *_f.glsl pair with Khronos'
# reference compiler (glslangValidator), assembled exactly the way
# create_shader() in src/Platform/GL/shader_utils.c does on Android:
#   "#version <300|310|320> es" + defines + precision block + file contents.
# create_shader() picks the version from the GL context (ES 3.0, 3.1 or 3.2),
# so each pair is checked at all three. Each pair is compiled and linked as
# one program, which also catches mismatched in/out variables between stages.
set -u
SHADER_DIR="${1:-resource/shaders}"
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

PRECISION='#ifdef GL_ES
#  ifdef GL_FRAGMENT_PRECISION_HIGH
     precision highp float;
#  else
     precision mediump float;
#  endif
#else
#  define lowp
#  define mediump
#  define highp
#endif
'

header_for() {
    case "$1" in
        300) printf '#version 300 es\n\n#define CAN_BILINEAR_FILTER\n%s' "$PRECISION" ;;
        310) printf '#version 310 es\n\n#define CAN_BILINEAR_FILTER\n#define K1_ES31\n%s' "$PRECISION" ;;
        320) printf '#version 320 es\n\n#define CAN_BILINEAR_FILTER\n#define K1_ES31\n#define K1_ES32\n%s' "$PRECISION" ;;
    esac
}

status=0
for ver in 300 310 320; do
    HEADER=$(header_for "$ver")
    for vs in "$SHADER_DIR"/*_v.glsl; do
        base=$(basename "$vs" _v.glsl)
        fs="$SHADER_DIR/${base}_f.glsl"
        if [ ! -f "$fs" ]; then
            echo "?? $base: no fragment shader"
            continue
        fi
        printf '%s\n' "$HEADER" > "$WORK/$base.vert"; cat "$vs" >> "$WORK/$base.vert"
        printf '%s\n' "$HEADER" > "$WORK/$base.frag"; cat "$fs" >> "$WORK/$base.frag"
        if out=$(glslangValidator -l "$WORK/$base.vert" "$WORK/$base.frag" 2>&1); then
            echo "OK  es$ver $base"
        else
            echo "ERR es$ver $base"
            echo "$out" | grep -v "^$WORK" | sed 's/^/    /'
            status=1
        fi
    done
done
exit $status
