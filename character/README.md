# Compile
cc main.c player.c animation.c -o main $(pkg-config --cflags --libs raylib) -lm && ./main
