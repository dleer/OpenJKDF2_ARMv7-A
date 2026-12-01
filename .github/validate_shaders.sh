#!/bin/bash
# Validate every resource/shaders/*_v.glsl + *_f.glsl pair with Khronos'
# reference compiler (glslangValidator), assembled exactly the way
# create_shader() in src/Platform/GL/shader_utils.c does on Android:
#   "#version 300 es" + defines + precision block + file contents.
# Each pair is compiled and linked as one program, which also catches
# mismatched in/out variables between the stages.
set -u
SHADER_DIR="${1:-resource/shaders}"
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

HEADER='#version 300 es

#define CAN_BILINEAR_FILTER
#ifdef GL_ES                        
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

status=0
for vs in "$SHADER_DIR"/*_v.glsl; do
    base=$(basename "$vs" _v.glsl)
    fs="$SHADER_DIR/${base}_f.glsl"
    if [ ! -f "$fs" ]; then
        echo "?? $base: no fragment shader"
        continue
    fi
    printf '%s' "$HEADER" > "$WORK/$base.vert"; cat "$vs" >> "$WORK/$base.vert"
    printf '%s' "$HEADER" > "$WORK/$base.frag"; cat "$fs" >> "$WORK/$base.frag"
    if out=$(glslangValidator -l "$WORK/$base.vert" "$WORK/$base.frag" 2>&1); then
        echo "OK  $base"
    else
        echo "ERR $base"
        echo "$out" | grep -v "^$WORK" | sed 's/^/    /'
        status=1
    fi
done
exit $status
