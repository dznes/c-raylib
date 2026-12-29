#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include <raylib.h>
#include <raymath.h>

#include "definitions.h" // Contains constants relevant to program

// Globals
static int w = SCREEN_WIDTH;
static int h = SCREEN_HEIGHT;
static Color bgColor; // set in main()
static Color fgColor; // opposite of background color, set in main()

static int gridSize = GRID_SIZE; // square grid
static float amplitude = AMPLITUDE;
static float oscilSpeed = OSCIl_SPEED;
static unsigned short oscilOption = OSCIL_OPTION; // for different altitude functions

static const char *imgFiles[IMG_ARRAY_SIZE] = {
    "resources/tile_1.png",
    "resources/tile_2.png",
    "resources/tile_3.png",
    "resources/tile_4.png",
    "resources/tile_5.png",
};
static Texture2D tileTexArray[IMG_ARRAY_SIZE];
static float stddev = DIST_STDDEV;
static int tileScale = TILE_SCALE;

static int *tileMap = NULL; // gridSize * gridSize texture indices
static size_t tileMapCapacity = 0;

// Function Declarations
static void handleEvents(void);
static void drawGame(void);
static float getAltitude(int rowIndex, int colIndex, Vector2 startPos, float speed, float maxAlt, unsigned short option);
static void drawTile(const Texture2D *tile, int x, int y, Vector2 startPos, int size, float altitude, bool showOutline);
static void drawText(bool showText);
static bool prepareAssets(const char *files[], size_t limit, int scale);
static Vector2 transform(Vector2 v);
static void reserveTileMap(size_t count);
static float randomNormal(float mean, float deviation);
static void arrangeRandomTiles(void);
static void cleanup(void);

// Entry Point
int main(void)
{
    srand((unsigned int)time(NULL));

    bgColor = BG_COLOR;
    fgColor = (Color){(unsigned char)(255 - bgColor.r),
                      (unsigned char)(255 - bgColor.g),
                      (unsigned char)(255 - bgColor.b),
                      255};

    SetTargetFPS(FPS);
    SetTraceLogLevel(LOG_ERROR);
    SetConfigFlags(FLAG_WINDOW_RESIZABLE);

    if (FULLSCREEN) // use full screen
    {
        // Monitor size can't be queried before InitWindow(); 0x0 means "use the monitor size"
        InitWindow(0, 0, SCREEN_TITLE);
        w = GetScreenWidth();
        h = GetScreenHeight();

        ToggleFullscreen();
    }
    else
    {
        InitWindow(w, h, SCREEN_TITLE);
    }

    if (w < 600)
        tileScale = 1;

    // Load images, perform relevant pre-operations and load them as textures
    if (prepareAssets(imgFiles, IMG_ARRAY_SIZE, tileScale))
    {
        printf("Loaded texture successfully\n");
    }
    else
    {
        printf("Texture loading failed\n");
        cleanup();
        return EXIT_FAILURE;
    }

    arrangeRandomTiles(); // allocate a normal distribution biased random index to each tile position

    while (!WindowShouldClose())
    {
        handleEvents();
        drawGame();
    }

    cleanup();
    return EXIT_SUCCESS;
}

static void handleEvents(void)
{
    if (IsWindowResized())
    {
        w = GetScreenWidth();
        h = GetScreenHeight();
        printf("%d\n", w);

        if (500 <= w && w < 900)
            tileScale = 2;
        else if (0 < w && w < 500)
            tileScale = 1;
        else
            tileScale = TILE_SCALE;

        if (prepareAssets(imgFiles, IMG_ARRAY_SIZE, tileScale))
            printf("Loaded texture successfully\n");
        else
            printf("Texture loading failed\n");
    }

    // Amplitude
    if (IsKeyDown(KEY_U))
        amplitude += 0.5f;
    if (IsKeyDown(KEY_J))
        amplitude -= 0.5f;

    // Oscillation Speed
    if (IsKeyPressed(KEY_I))
        oscilSpeed += 0.5f;
    if (IsKeyPressed(KEY_K))
        oscilSpeed -= 0.5f;

    // Grid Size (clamped before rearranging, so the map always matches the grid)
    if (IsKeyPressed(KEY_O))
    {
        if (gridSize < MAX_GRID_SIZE)
            gridSize += 1;
        arrangeRandomTiles();
    }
    if (IsKeyPressed(KEY_L))
    {
        if (gridSize > 1)
            gridSize -= 1;
        arrangeRandomTiles();
    }

    // Standard Deviation
    if (IsKeyPressed(KEY_Y))
    {
        stddev = Clamp(stddev + 0.4f, 0.0f, 3.0f);
        arrangeRandomTiles();
    }
    if (IsKeyPressed(KEY_H))
    {
        stddev = Clamp(stddev - 0.4f, 0.0f, 3.0f);
        arrangeRandomTiles();
    }

    // Oscillation pattern: keys 1 to 9 (raylib key codes are consecutive)
    for (int key = KEY_ONE; key <= KEY_NINE; key++)
    {
        if (IsKeyPressed(key))
            oscilOption = (unsigned short)(key - KEY_ONE + 1);
    }

    // Revert to original values
    if (IsKeyPressed(KEY_R))
    {
        gridSize = GRID_SIZE;
        amplitude = AMPLITUDE;
        oscilSpeed = OSCIl_SPEED;
        stddev = DIST_STDDEV;
        arrangeRandomTiles();
    }

    amplitude = Clamp(amplitude, 0.0f, MAX_AMPLITUDE);
    oscilSpeed = Clamp(oscilSpeed, 0.0f, MAX_OSCIL_SPEED);
}

static void drawGame(void)
{
    BeginDrawing();
    ClearBackground(bgColor);

    Vector2 startPos = {(float)w / 2.0f, (float)h / 2.0f}; // center of the screen

    for (int rowIndex = 0; rowIndex < gridSize; rowIndex++)
    {
        for (int colIndex = 0; colIndex < gridSize; colIndex++)
        {
            int i = (rowIndex * gridSize) + colIndex;
            float altitude = getAltitude(rowIndex, colIndex, startPos, oscilSpeed, amplitude, oscilOption);

            drawTile(&tileTexArray[tileMap[i]], colIndex, rowIndex, startPos, gridSize, altitude, false);
        }
    }
    drawText(SHOW_TEXT);

    EndDrawing();
}

// Was the getAlt lambda in the C++ version; its captures are now parameters
static float getAltitude(int rowIndex, int colIndex, Vector2 startPos, float speed, float maxAlt, unsigned short option)
{
    float t = (float)GetTime() * speed;
    float x = (float)rowIndex;
    float y = (float)colIndex;

    // Center of grid (adjust if needed)
    float cx = startPos.x * 0.5f;
    float cy = startPos.y * 0.5f;

    float dx = x - cx;
    float dy = y - cy;
    float r = sqrtf(dx * dx + dy * dy);
    float theta = atan2f(dy, dx);

    switch (option)
    {
    case 1: // wave along rows
        return sinf(x + t) * maxAlt;

    case 2: // wave along columns
        return sinf(y + t) * maxAlt;

    case 3: // grid interference
        return sinf(x + t) * sinf(y + t) * maxAlt;

    case 4: // standing radial wave
        return sinf(t) * cosf(r) * maxAlt;

    case 5: // traveling radial ripple
        return sinf(t - r) * maxAlt;

    case 6: // checkerboard pulse
        return (((rowIndex + colIndex) & 1) ? 1.0f : -1.0f) * sinf(t) * maxAlt;

    case 7: // diagonal plane wave
        return sinf(x + y - t) * maxAlt;

    case 8: // spiral wave
        return sinf(theta + t - r * 0.5f) * maxAlt;

    case 9: // row/column phase offset
        return (sinf(t + x * 0.5f) + sinf(t + y * 0.5f)) * 0.5f * maxAlt;

    default:
        return 0.0f;
    }
}

static void drawTile(const Texture2D *tile, int x, int y, Vector2 startPos, int size, float altitude, bool showOutline)
{
    Vector2 isoCoords = transform((Vector2){(float)(x * tile->width), (float)(y * tile->height)}); // isometric transformation
    isoCoords.x = startPos.x + (isoCoords.x / 2.0f) - (float)(tile->width / 2);
    isoCoords.y = startPos.y + (isoCoords.y / 2.0f) - (float)(tile->height * size / 4);

    isoCoords.y -= altitude; // Makes the tile appear elevated
    if (showOutline)
        DrawRectangleLines((int)isoCoords.x, (int)isoCoords.y, tile->width, tile->height, RED); // Show outline of tiles

    DrawTexture(*tile, (int)isoCoords.x, (int)isoCoords.y, fgColor);
}

static void drawText(bool showText)
{
    if (!showText)
        return;

    // Top Left Text
    int vertInterval = 20;
    int startDistVert = 5;
    DrawText(TextFormat("Grid: %dx%d", gridSize, gridSize), 5, startDistVert + (vertInterval * 0), 20, fgColor);
    DrawText(TextFormat("Oscillation Speed: %.1f", oscilSpeed), 5, startDistVert + (vertInterval * 1), 20, fgColor);
    DrawText(TextFormat("Amplitude: %.1f", amplitude), 5, startDistVert + (vertInterval * 2), 20, fgColor);
    DrawText(TextFormat("Standard Deviation: %.1f", stddev), 5, startDistVert + (vertInterval * 3), 20, fgColor);

    // Bottom Left Text
    vertInterval = 15;
    startDistVert = 15;
    DrawText("( O/L ) for Grid Size", 5, h - (5 * vertInterval + startDistVert), 10, fgColor);
    DrawText("( I/K ) for Oscillation speed", 5, h - (4 * vertInterval + startDistVert), 10, fgColor);
    DrawText("( U/J ) for Amplitude", 5, h - (3 * vertInterval + startDistVert), 10, fgColor);
    DrawText("( Y/H ) for Std Dev", 5, h - (2 * vertInterval + startDistVert), 10, fgColor);
    DrawText("( 1, 2, ..., 9 ) for Options", 5, h - (1 * vertInterval + startDistVert), 10, fgColor);
    DrawText("( R ) to Reset", 5, h - (0 * vertInterval + startDistVert), 10, fgColor);
}

static bool prepareAssets(const char *files[], size_t limit, int scale)
{
    for (size_t i = 0; i < limit; i++)
    {
        if (tileTexArray[i].id)
            UnloadTexture(tileTexArray[i]);

        Image tileImg = LoadImage(files[i]);                                    // upload to RAM
        ImageResizeNN(&tileImg, tileImg.width * scale, tileImg.height * scale); // 32x32 -> 64x64 (w/ nearest neighbour)
        tileTexArray[i] = LoadTextureFromImage(tileImg);                        // upload to VRAM
        UnloadImage(tileImg);                                                   // unload from RAM

        if (!tileTexArray[i].id)
            return false;
    }
    return true;
}

static Vector2 transform(Vector2 v)
{
    /*
     * Apply matrix transformation
     * M = [+1.0 -1.0]
     *     [+0.5 +0.5]
     *
     * v = <x, y>
     *
     * v' = Mv
     */
    return (Vector2){1.0f * v.x - 1.0f * v.y,
                     0.5f * v.x + 0.5f * v.y};
}

// Replaces vector::resize; only ever grows
static void reserveTileMap(size_t count)
{
    if (count <= tileMapCapacity)
        return;

    int *resized = realloc(tileMap, count * sizeof *resized);
    if (!resized)
    {
        fprintf(stderr, "Out of memory\n");
        cleanup();
        exit(EXIT_FAILURE);
    }
    tileMap = resized;
    tileMapCapacity = count;
}

// Replaces std::normal_distribution (Box-Muller transform)
static float randomNormal(float mean, float deviation)
{
    float u1 = (float)(((double)rand() + 1.0) / ((double)RAND_MAX + 1.0)); // (0, 1], avoids log(0)
    float u2 = (float)((double)rand() / ((double)RAND_MAX + 1.0));

    return mean + deviation * sqrtf(-2.0f * logf(u1)) * cosf(2.0f * PI * u2);
}

static void arrangeRandomTiles(void)
{
    size_t count = (size_t)gridSize * (size_t)gridSize;
    float mean = floorf((float)IMG_ARRAY_SIZE / 2.0f);

    reserveTileMap(count);

    for (size_t i = 0; i < count; i++)
    {
        float x;
        do
        {
            x = randomNormal(mean, stddev);
        } while (x < 0.0f || x > (float)(IMG_ARRAY_SIZE - 1));

        tileMap[i] = (int)roundf(x);
    }
}

static void cleanup(void)
{
    for (size_t i = 0; i < IMG_ARRAY_SIZE; i++)
    {
        if (tileTexArray[i].id)
            UnloadTexture(tileTexArray[i]);
    }
    free(tileMap);
    tileMap = NULL;
    tileMapCapacity = 0;
    CloseWindow();
}
