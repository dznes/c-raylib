# Compile
cc main.c -o main $(pkg-config --cflags --libs raylib) -lm && ./main

