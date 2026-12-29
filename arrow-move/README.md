# Compile
cc main.c player.c -o main $(pkg-config --cflags --libs raylib) -lm && ./main
