# Compile
cc main.c tileset.c player.c enemy.c monster.c weapon.c animation.c lighting.c -o main $(pkg-config --cflags --libs raylib) -lm && ./main
