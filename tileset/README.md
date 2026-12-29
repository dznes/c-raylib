# Compile
cc main.c tileset.c player.c animation.c -o main $(pkg-config --cflags --libs raylib) -lm && ./main
