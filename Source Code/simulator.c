#include "simulator.h"

// --------Keys--------
int key_moveRight = KEY_D;
int key_moveLeft = KEY_A;
int key_moveDown = KEY_S;
int key_moveUp = KEY_W;
int key_moveBackward = KEY_Q;
int key_moveForward = KEY_E;

int key_dirRight = KEY_RIGHT;
int key_dirLeft = KEY_LEFT;
int key_dirDown = KEY_DOWN;
int key_dirUp = KEY_UP;

int key_pixelIncrease = KEY_Z;
int key_pixelDecrease = KEY_X;
int key_selectionMode = KEY_C;

int key_pause = KEY_SPACE;
int key_advance = KEY_LEFT_SHIFT;
int key_menu = KEY_ESCAPE;

// --------General--------
char exePath[UINT16_MAX];
char saveLoadText[64];

PixelType currentPixel;
Direction currentDir = Right;

int count = 1;
int tickCounter = 1;
int saveLoadTextLength;
int menuPixel;

int selectionStartX = 0;
int selectionStartY = 0;
int selectionEndX = 0;
int selectionEndY = 0;

// --------General Booleans--------
bool doNOTplace = false;
bool shouldClose = false;
bool selectionMode = false;
bool drawSelection = false;
bool paused = false;

// --------Menu Booleans--------
bool menu = false;
bool configMenu = false;
bool loadMenu = false;
bool saveMenu = false;
bool clearMenu = false;
bool exitMenu = false;

// --------Functions--------
void HandleInput();
void TickPixels();
void DrawPixels();
void DrawUI();
void HandleMenu();

void InitSimulator()
{
    SetConfigFlags(FLAG_WINDOW_UNDECORATED);
    InitWindow(trueScreenWidth, trueScreenHeight, "Color Circuitry");

    trueScreenWidth = GetMonitorWidth(GetCurrentMonitor());
    trueScreenHeight = GetMonitorHeight(GetCurrentMonitor());
    pixelSize = trueScreenHeight / 45;
    canvasHeight = trueScreenHeight / 8;
    menuPixel = pixelSize / 2;

    SetWindowSize(trueScreenWidth, trueScreenHeight);
    SetWindowPosition(0, 0);
    SetTargetFPS(fps);
    SetExitKey(0);

    while (!WindowShouldClose() && !shouldClose)
    {
        BeginDrawing();
        ClearBackground(BLACK);

        if (!menu)
        {
            if (!paused)
            {
                if (tickCounter == tpf)
                {
                    TickPixels();
                    tickCounter = 1;
                }
                else
                {
                    tickCounter++;
                }
            }
            if (IsKeyPressed(key_advance))
                TickPixels();
        }

        DrawPixels();
        DrawUI();

        if (menu)
            HandleMenu();
        if (!doNOTplace)
            HandleInput();

        if (IsKeyPressed(key_menu))
        {
            if (loadMenu || saveMenu || exitMenu)
            {
                loadMenu = false;
                saveMenu = false;
                exitMenu = false;
            }
            else
                menu = !menu;
        }
        if (IsMouseButtonUp(MOUSE_BUTTON_LEFT) && !menu)
            doNOTplace = false;

        EndDrawing();
    }

    CloseWindow();
}

void HandleInput()
{
    if (IsKeyPressed(key_pause))
        paused = !paused;

    if (IsKeyPressed(key_selectionMode))
    {
        selectionMode = !selectionMode;
        if ((selectionPixels) != ((void *)0))
            (selectionPixels) = ((void *)0);
    }

    if (IsKeyPressed(key_dirRight))
        currentDir = Right;
    else if (IsKeyPressed(key_dirLeft))
        currentDir = Left;
    else if (IsKeyPressed(key_dirDown))
        currentDir = Down;
    else if (IsKeyPressed(key_dirUp))
        currentDir = Up;

    if (tickCounter == tpf)
    {
        if (IsKeyDown(key_moveRight))
            screenPosX++;
        if (IsKeyDown(key_moveLeft))
            screenPosX--;
        if (IsKeyDown(key_moveDown))
            screenPosY++;
        if (IsKeyDown(key_moveUp))
            screenPosY--;
    }

    if (IsKeyPressed(key_pixelIncrease) || GetMouseWheelMove() > 0)
    {
        pixelSize++;
        screenWidth = trueScreenWidth / pixelSize;
        screenHeight = (trueScreenHeight - canvasHeight) / pixelSize;
    }
    else if ((IsKeyPressed(key_pixelDecrease) || GetMouseWheelMove() < 0) && pixelSize > 1)
    {
        pixelSize--;
        screenWidth = trueScreenWidth / pixelSize;
        screenHeight = (trueScreenHeight - canvasHeight) / pixelSize;
    }

    if (IsKeyPressed(key_moveForward))
        screenPosZ++;
    else if (IsKeyPressed(key_moveBackward))
        screenPosZ--;

    int keyPressed = GetKeyPressed();
    if (keyPressed >= KEY_ZERO && keyPressed <= KEY_NINE)
    {
        if (count <= -1)
        {
            currentPixel = 0;
            count = 1;
        }

        currentPixel += (keyPressed - 48) * (int)pow(10, count);
        printf("Current Pixel <%d>\n", currentPixel);
        count--;
    }

    Vector2 mousePos = GetMousePosition();
    bool selectPixels = mousePos.y >= trueScreenHeight - canvasHeight;

    mousePos.x = floorf(mousePos.x / pixelSize);
    mousePos.y = floorf(mousePos.y / pixelSize);

    int startX = selectionStartX > selectionEndX ? selectionEndX : selectionStartX;
    int startY = selectionStartY > selectionEndY ? selectionEndY : selectionStartY;
    int endX = selectionStartX > selectionEndX ? selectionStartX : selectionEndX;
    int endY = selectionStartY > selectionEndY ? selectionStartY : selectionEndY;

    if (!selectPixels)
    {
        int posToDrawX = startX;
        int posToDrawY = startY;

        if (selectionMode && IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
        {
            selectionStartX = mousePos.x + screenPosX;
            selectionStartY = mousePos.y + screenPosY;
            posToDrawX = startX + screenPosX;
            posToDrawY = startY + screenPosY;
            drawSelection = true;
        }
        else if (selectionMode && IsMouseButtonDown(MOUSE_BUTTON_RIGHT))
        {
            selectionEndX = mousePos.x + screenPosX;
            selectionEndY = mousePos.y + screenPosY;
        }

        if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
        {
            selectionEndX = selectionStartX;
            selectionEndY = selectionStartY;
        }
        if (IsMouseButtonReleased(MOUSE_BUTTON_RIGHT))
            drawSelection = false;

        if (drawSelection && (selectionStartX - selectionEndX != 0 || selectionStartY - selectionEndY != 0))
            DrawRectangleLines((posToDrawX - screenPosX) * pixelSize, (posToDrawY - screenPosY) * pixelSize, (abs(selectionStartX - selectionEndX) + 1) * pixelSize + 1, (abs(selectionStartY - selectionEndY) + 1) * pixelSize + 1, WHITE);
        else
            DrawRectangleLines(mousePos.x * pixelSize, mousePos.y * pixelSize, pixelSize + 1, pixelSize + 1, WHITE);
    }

    if (selectionMode)
    {
        if (IsMouseButtonReleased(MOUSE_BUTTON_RIGHT))
        {
            if ((selectionPixels) != ((void *)0))
                (selectionPixels) = ((void *)0);

            int xCount = -1;
            for (int x = startX; x <= endX; x++)
            {
                xCount++;
                int yCount = -1;
                for (int y = startY; y <= endY; y++)
                {
                    yCount++;
                    Position pixelPos = {x, y, screenPosZ};
                    Pixel *pixelToAdd;
                    HASH_FIND(hh, pixels, &pixelPos, sizeof(Position), pixelToAdd);
                    if (pixelToAdd == NULL)
                        continue;

                    Pixel *newPixel = (Pixel *)malloc(sizeof *newPixel);
                    Position newKey = {xCount, yCount, 0};
                    newPixel->key = newKey;
                    newPixel->type = pixelToAdd->type;
                    newPixel->dir = pixelToAdd->dir;
                    HASH_ADD(hh, selectionPixels, key, sizeof(Position), newPixel);
                }
            }
        }

        int selectionWidth = endX - startX + 1;
        int selectionHeight = endY - startY + 1;
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
        {
            for (int x = 0; x < selectionWidth; x++)
            {
                for (int y = 0; y < selectionHeight; y++)
                {
                    Position pixelPos = {x, y, 0};
                    Pixel *pixelToAdd;
                    HASH_FIND(hh, selectionPixels, &pixelPos, sizeof(Position), pixelToAdd);
                    if (pixelToAdd == NULL)
                        continue;

                    Position newPos = {pixelToAdd->key.x + mousePos.x + screenPosX, pixelToAdd->key.y + mousePos.y + screenPosY, screenPosZ};
                    AddPixel(newPos, pixelToAdd->type, pixelToAdd->dir);
                }
            }
        }
        return;
    }

    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT))
    {
        if (selectPixels)
        {
            int uiPixelSize = trueScreenHeight / 45;
            for (int i = 0; i < PixelTypeCount; i++)
            {
                Vector2 sMousePos = GetMousePosition();
                sMousePos.x = sMousePos.x / uiPixelSize;
                sMousePos.y = sMousePos.y / uiPixelSize;
                PixelBehaviour sBehaviour = behaviours[i];
                if (sMousePos.x >= sBehaviour.selectorPositionX && sMousePos.x <= sBehaviour.selectorPositionX + uiPixelSize && sMousePos.y >= sBehaviour.selectorPositionY && sMousePos.y <= sBehaviour.selectorPositionY + uiPixelSize)
                    currentPixel = i;
            }
        }
        else if (currentPixel >= 0 && currentPixel < PixelTypeCount)
        {
            Position pos;
            pos.x = (int)mousePos.x + screenPosX;
            pos.y = (int)mousePos.y + screenPosY;
            pos.z = screenPosZ;

            AddPixel(pos, currentPixel, currentDir);
        }
        else
        {
            printf("ERROR: Pixel of ID <%d> does NOT exist. The highest ID is <%d>.\n", currentPixel, PixelTypeCount - 1);
        }
    }
    else if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT) && !selectPixels)
    {
        Position pos;
        pos.x = (int)mousePos.x + screenPosX;
        pos.y = (int)mousePos.y + screenPosY;
        pos.z = screenPosZ;

        if (GetPixel(pos) != NULL)
        {
            RemovePixel(pos);
        }
    }
}

void TickPixels()
{
    Pixel *pixel, *tmp;
    HASH_ITER(hh, pixels, pixel, tmp)
    {
        if (behaviours[pixel->type].isGen && pixel->type != WireInverter)
            continue;

        pixel->red = 0;
        pixel->green = 0;
        pixel->blue = 0;

        pixel->extraRed = 0;
        pixel->extraGreen = 0;
        pixel->extraBlue = 0;

        for (int i = 0; i < 6; i++)
        {
            pixel->inpColor[i] = BLACK;
            pixel->inpUsed[i] = false;
        }
    }
    if ((modKeys) != ((void *)0))
        (modKeys) = ((void *)0);

    Generator *inverter, *tmpInverter;
    HASH_ITER(hh, postGens, inverter, tmpInverter)
    {
        ExecuteGeneratorBehaviour(*inverter);
    }

    Generator *gen, *tmpGen;
    HASH_ITER(hh, generators, gen, tmpGen)
    {
        ExecuteGeneratorBehaviour(*gen);
    }

    Modifier *oldMod, *tmpOldMod;
    HASH_ITER(hh, oldMods, oldMod, tmpOldMod)
    {
        ExecutePixelBehaviour(GetPixel(oldMod->key.pos), oldMod->key.genPos);
    }
    if ((oldMods) != ((void *)0))
        (oldMods) = ((void *)0);

    Modifier *mod, *tmpMod;
    HASH_ITER(hh, modifiers, mod, tmpMod)
    {
        HASH_ADD(hh, oldMods, key, sizeof(ModKey), mod);
    }
    if ((modifiers) != ((void *)0))
        (modifiers) = ((void *)0);
}

void DrawPixels()
{
    if ((selectionPixels) != ((void *)0) && !menu)
    {
        Vector2 mousePos = GetMousePosition();
        mousePos.x = floorf(mousePos.x / pixelSize);
        mousePos.y = floorf(mousePos.y / pixelSize);
        int selectionWidth = abs(selectionEndX - selectionStartX) + 1;
        int selectionHeight = abs(selectionEndY - selectionStartY) + 1;
        ;

        DrawRectangleLines(mousePos.x * pixelSize, mousePos.y * pixelSize, selectionWidth * pixelSize + 1, selectionHeight * pixelSize + 1, WHITE);

        Pixel *selection, *tmpSelection;
        HASH_ITER(hh, selectionPixels, selection, tmpSelection)
        {
            Position placeholderPos = {selection->key.x + mousePos.x + screenPosX, selection->key.y + mousePos.y + screenPosY, screenPosZ};
            Pixel placeholderPixel;
            placeholderPixel.key = placeholderPos;
            placeholderPixel.type = selection->type;
            placeholderPixel.dir = selection->dir;
            placeholderPixel.red = 0;
            placeholderPixel.green = 0;
            placeholderPixel.blue = 0;
            placeholderPixel.extraRed = 0;
            placeholderPixel.extraGreen = 0;
            placeholderPixel.extraBlue = 0;
            DrawPixelBehaviour(placeholderPixel);
        }
    }

    Pixel *pixel, *tmp;
    HASH_ITER(hh, pixels, pixel, tmp)
    {
        if (pixel->key.x - screenPosX < -1 || pixel->key.x - screenPosX > screenWidth || pixel->key.y - screenPosY < -1 || pixel->key.y - screenPosY > screenHeight || pixel->key.z != screenPosZ + 1)
            continue;
        DrawPixelBehaviour(*pixel);
    }

    Color tBlack = {0, 0, 0, 127};
    DrawRectangle(0, 0, trueScreenWidth, trueScreenHeight, tBlack);

    HASH_ITER(hh, pixels, pixel, tmp)
    {
        if (pixel->key.x - screenPosX < -1 || pixel->key.x - screenPosX > screenWidth || pixel->key.y - screenPosY < -1 || pixel->key.y - screenPosY > screenHeight || pixel->key.z != screenPosZ)
            continue;
        DrawPixelBehaviour(*pixel);
    }
}

void DrawUI()
{
    int currentPixelSize = pixelSize;
    pixelSize = trueScreenHeight / 45;

    char screenPosText[255];
    sprintf(screenPosText, "XYZ <%d, %d, %d>", screenPosX, screenPosY, screenPosZ);
    DrawText(screenPosText, pixelSize * 4 / 3, pixelSize * 4 / 3, pixelSize, WHITE);

    char pixelSizeText[64];
    sprintf(pixelSizeText, "Size: %d", currentPixelSize);
    DrawText(pixelSizeText, pixelSize * 4 / 3, pixelSize * 8 / 3, pixelSize, WHITE);

    char currentPixelText[64];
    sprintf(currentPixelText, "Pixel ID: %d", currentPixel);
    DrawText(currentPixelText, pixelSize * 4 / 3, pixelSize * 4, pixelSize, WHITE);

    DrawRectangle(0, trueScreenHeight - canvasHeight, trueScreenWidth, canvasHeight, BLACK);
    DrawRectangle(0, trueScreenHeight - canvasHeight, trueScreenWidth, pixelSize, WHITE);

    Pixel placeholderPixel;
    placeholderPixel.red = 0;
    placeholderPixel.green = 0;
    placeholderPixel.blue = 0;
    placeholderPixel.extraRed = 0;
    placeholderPixel.extraGreen = 0;
    placeholderPixel.extraBlue = 0;
    placeholderPixel.dir = currentDir;

    for (int i = 0; i < PixelTypeCount; i++)
    {
        Position pixelPos = {1 + i * 2 + screenPosX, 41 + screenPosY, screenPosZ};
        if (i >= 39)
        {
            pixelPos.y += 2;
            pixelPos.x -= 78;
        }
        placeholderPixel.key = pixelPos;

        placeholderPixel.type = i;
        DrawPixelBehaviour(placeholderPixel);
    }
    pixelSize = currentPixelSize;
}

void HandleClear()
{
    Font defaultFont = GetFontDefault();
    int fontSize = menuPixel * 4;

    int buttonWidth = trueScreenWidth / 4 - menuPixel * 6;
    int buttonHeight = trueScreenHeight / 8;
    int yesX = trueScreenWidth / 4 + menuPixel * 4;
    int noX = yesX + buttonWidth + menuPixel * 4;
    int buttonY = trueScreenHeight / 2 + menuPixel * 8;

    SetTextLineSpacing(menuPixel / 4);
    Vector2 exitTextSize = MeasureTextEx(defaultFont, "Are you sure you want to clear the screen?", fontSize / 2, menuPixel / 4);
    DrawText("Are you sure you want to clear the screen?", trueScreenWidth / 2 - exitTextSize.x / 2, trueScreenHeight / 4 + trueScreenHeight / 16 - exitTextSize.y / 2, fontSize / 2, WHITE);
    Vector2 lostTextSize = MeasureTextEx(defaultFont, "All pixels will be DELETED!", fontSize / 2, menuPixel / 4);
    DrawText("All pixels will be DELETED!", trueScreenWidth / 2 - lostTextSize.x / 2, trueScreenHeight / 4 + trueScreenHeight / 8 - lostTextSize.y / 2, fontSize / 2, RED);

    Vector2 mousePos = GetMousePosition();
    Color yesColor = WHITE;
    Color noColor = WHITE;
    if (mousePos.y >= buttonY && mousePos.y <= buttonY + buttonHeight)
    {
        if (mousePos.x >= yesX && mousePos.x <= yesX + buttonWidth)
        {
            yesColor = YELLOW;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                HASH_CLEAR(hh, pixels);
                HASH_CLEAR(hh, generators);
                HASH_CLEAR(hh, modifiers);
                HASH_CLEAR(hh, oldMods);
                HASH_CLEAR(hh, modKeys);
                clearMenu = false;
            }
        }
        else if (mousePos.x >= noX && mousePos.x <= noX + buttonWidth)
        {
            noColor = YELLOW;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
                clearMenu = false;
        }
    }

    SetTextLineSpacing(menuPixel / 2);
    Vector2 yesSize = MeasureTextEx(defaultFont, "YES", fontSize, menuPixel / 2);
    DrawRectangle(yesX, buttonY, buttonWidth, buttonHeight, WHITE);
    DrawRectangle(yesX + menuPixel / 2, buttonY + menuPixel / 2, buttonWidth - menuPixel, buttonHeight - menuPixel, DARKGREEN);
    DrawText("YES", yesX + buttonWidth / 2 - yesSize.x / 2, buttonY + buttonHeight / 2 - yesSize.y / 2, fontSize, yesColor);

    Vector2 noSize = MeasureTextEx(defaultFont, "NO", fontSize, menuPixel / 2);
    DrawRectangle(noX, buttonY, buttonWidth, buttonHeight, WHITE);
    DrawRectangle(noX + menuPixel / 2, buttonY + menuPixel / 2, buttonWidth - menuPixel, buttonHeight - menuPixel, RED);
    DrawText("NO", noX + buttonWidth / 2 - noSize.x / 2, buttonY + buttonHeight / 2 - noSize.y / 2, fontSize, noColor);
}

bool GetFolder(const char *folderName)
{
    bool foundBaseDir = false;
    strcpy(exePath, GetApplicationDirectory());
    int pathLen = strlen(exePath);
    for (int i = pathLen; i > 0; i--)
    {
        if (exePath[i] == '/' || exePath[i] == '\\')
        {
            exePath[i + 1] = '\0';
            foundBaseDir = true;
            break;
        }
    }
    if (!foundBaseDir)
        return false;

    strcat(exePath, folderName);
    if (DirectoryExists(exePath))
        return true;

    MakeDirectory(exePath);
    return true;
}

void Save()
{
    if (!GetFolder("Saves"))
        return;
    char fullName[UINT16_MAX];

    strcpy(fullName, exePath);
    strcat(fullName, "\\");
    strcat(fullName, saveLoadText);
    strcat(fullName, ".save");

    FILE *saveFile = fopen(fullName, "w");
    Pixel *savePixel, *tmpSavePixel;
    HASH_ITER(hh, pixels, savePixel, tmpSavePixel)
    {
        fprintf(saveFile, "<%d,%d,%d,%d,%d>\n", savePixel->type, savePixel->key.x, savePixel->key.y, savePixel->key.z, savePixel->dir);
    }
    fclose(saveFile);
    strcpy(saveLoadText, "");
    saveMenu = false;
}

void Load()
{
    if (!GetFolder("Saves"))
        return;
    char fullName[UINT16_MAX];

    strcpy(fullName, exePath);
    strcat(fullName, "\\");
    strcat(fullName, saveLoadText);
    strcat(fullName, ".save");

    FILE *saveFile = fopen(fullName, "r");
    if (saveFile == NULL)
        return;

    HASH_CLEAR(hh, pixels);
    HASH_CLEAR(hh, generators);
    HASH_CLEAR(hh, modifiers);
    HASH_CLEAR(hh, oldMods);
    HASH_CLEAR(hh, modKeys);

    fseek(saveFile, 0L, SEEK_END);
    size_t fileSize = ftell(saveFile);
    rewind(saveFile);

    char *buffer = (char *)malloc(fileSize + 1);
    size_t bytesRead = fread(buffer, sizeof(char), fileSize, saveFile);
    buffer[bytesRead] = '\0';
    fclose(saveFile);

    int valueToUse = 0;
    int intValue = 0;
    int sign = 1;
    bool addValue = false;

    Position pixelPos = {0, 0, 0};
    PixelType pixelType = Bulb;
    Direction pixelDir = Right;

    for (int i = 0; i < bytesRead; i++)
    {
        switch (buffer[i])
        {
        case '<':
        case '\0':
        case '\r':
        case '\t':
        case '\n':
        case ' ':
            continue;

        case '>':
        case ',':
            valueToUse++;
            addValue = true;
            break;

        case '-':
            sign = -1;
            break;

        default:
            if (buffer[i] < '0' || buffer[i] > '9')
                continue;

            intValue = intValue * 10 + (buffer[i] - '0');
        }

        if (addValue)
        {
            switch (valueToUse)
            {
            case 1:
                pixelType = intValue * sign;
                break;

            case 2:
                pixelPos.x = intValue * sign;
                break;

            case 3:
                pixelPos.y = intValue * sign;
                break;

            case 4:
                pixelPos.z = intValue * sign;
                break;

            case 5:
                pixelDir = intValue * sign;
                AddPixel(pixelPos, pixelType, pixelDir);
                valueToUse = 0;
                break;

            default:
                break;
            }
            addValue = false;
            intValue = 0;
            sign = 1;
        }
    }

    strcpy(saveLoadText, "");
    loadMenu = false;
}

void HandleSaveLoad()
{
    Font defaultFont = GetFontDefault();
    int fontSize = menuPixel * 2;

    int buttonWidth = trueScreenWidth / 4 - menuPixel * 6;
    int buttonHeight = trueScreenHeight / 8;
    int yesX = trueScreenWidth / 4 + menuPixel * 4;
    int noX = yesX + buttonWidth + menuPixel * 4;
    int buttonY = trueScreenHeight / 2 + menuPixel * 8;

    char textThing[64];
    char confirmText[8];
    if (saveMenu)
    {
        strcpy(textThing, "File name to save:");
        strcpy(confirmText, "Save");
    }
    else
    {
        strcpy(textThing, "File name to load:");
        strcpy(confirmText, "Load");
    }

    SetTextLineSpacing(menuPixel / 4);
    Vector2 textThingSize = MeasureTextEx(defaultFont, textThing, fontSize, menuPixel / 4);
    DrawText(textThing, trueScreenWidth / 2 - textThingSize.x / 2, trueScreenHeight / 4 + trueScreenHeight / 16 - textThingSize.y / 2, fontSize, WHITE);

    char charPressed = (char)GetCharPressed();
    if (charPressed != 0)
    {
        if (saveLoadTextLength < 63)
        {
            strncat(saveLoadText, &charPressed, 1);
            saveLoadTextLength++;
        }
    }
    if (!IsFileNameValid(saveLoadText) || IsKeyPressed(KEY_BACKSPACE))
    {
        saveLoadText[saveLoadTextLength - 2] = '\0';
        saveLoadTextLength--;
    }

    int saveLoadTextSize = MeasureText(saveLoadText, fontSize);
    int textBoxY = trueScreenHeight / 2 - menuPixel * 3;
    DrawRectangle(trueScreenWidth / 4 + menuPixel * 2, textBoxY, trueScreenWidth / 2 - menuPixel * 4, menuPixel * 6, WHITE);
    DrawText(saveLoadText, trueScreenWidth / 2 - saveLoadTextSize / 2, textBoxY + menuPixel * 2, fontSize, BLACK);

    Vector2 mousePos = GetMousePosition();
    Color yesColor = WHITE;
    Color noColor = WHITE;
    if (mousePos.y >= buttonY && mousePos.y <= buttonY + buttonHeight)
    {
        if (mousePos.x >= yesX && mousePos.x <= yesX + buttonWidth)
        {
            yesColor = YELLOW;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                if (saveMenu)
                    Save();
                else
                    Load();
            }
        }
        else if (mousePos.x >= noX && mousePos.x <= noX + buttonWidth)
        {
            noColor = YELLOW;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                saveMenu = false;
                loadMenu = false;
                strcpy(saveLoadText, "");
            }
        }
    }

    SetTextLineSpacing(menuPixel / 2);
    Vector2 yesSize = MeasureTextEx(defaultFont, confirmText, fontSize, menuPixel / 2);
    DrawRectangle(yesX, buttonY, buttonWidth, buttonHeight, WHITE);
    DrawRectangle(yesX + menuPixel / 2, buttonY + menuPixel / 2, buttonWidth - menuPixel, buttonHeight - menuPixel, DARKGREEN);
    DrawText(confirmText, yesX + buttonWidth / 2 - yesSize.x / 2, buttonY + buttonHeight / 2 - yesSize.y / 2, fontSize * 2, yesColor);

    Vector2 noSize = MeasureTextEx(defaultFont, "Return", fontSize, menuPixel / 2);
    DrawRectangle(noX, buttonY, buttonWidth, buttonHeight, WHITE);
    DrawRectangle(noX + menuPixel / 2, buttonY + menuPixel / 2, buttonWidth - menuPixel, buttonHeight - menuPixel, RED);
    DrawText("Return", noX + buttonWidth / 2 - noSize.x / 2, buttonY + buttonHeight / 2 - noSize.y / 2, fontSize * 2, noColor);
}

void HandleExit()
{
    Font defaultFont = GetFontDefault();
    int fontSize = menuPixel * 4;

    int buttonWidth = trueScreenWidth / 4 - menuPixel * 6;
    int buttonHeight = trueScreenHeight / 8;
    int yesX = trueScreenWidth / 4 + menuPixel * 4;
    int noX = yesX + buttonWidth + menuPixel * 4;
    int buttonY = trueScreenHeight / 2 + menuPixel * 8;

    SetTextLineSpacing(menuPixel / 4);
    Vector2 exitTextSize = MeasureTextEx(defaultFont, "Are you sure you want to exit?", fontSize / 2, menuPixel / 4);
    DrawText("Are you sure you want to exit?", trueScreenWidth / 2 - exitTextSize.x / 2, trueScreenHeight / 4 + trueScreenHeight / 16 - exitTextSize.y / 2, fontSize / 2, WHITE);
    Vector2 lostTextSize = MeasureTextEx(defaultFont, "All unsaved progress will be LOST!", fontSize / 2, menuPixel / 4);
    DrawText("All unsaved progress will be LOST!", trueScreenWidth / 2 - lostTextSize.x / 2, trueScreenHeight / 4 + trueScreenHeight / 8 - lostTextSize.y / 2, fontSize / 2, RED);

    Vector2 mousePos = GetMousePosition();
    Color yesColor = WHITE;
    Color noColor = WHITE;
    if (mousePos.y >= buttonY && mousePos.y <= buttonY + buttonHeight)
    {
        if (mousePos.x >= yesX && mousePos.x <= yesX + buttonWidth)
        {
            yesColor = YELLOW;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
                shouldClose = true;
        }
        else if (mousePos.x >= noX && mousePos.x <= noX + buttonWidth)
        {
            noColor = YELLOW;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
                exitMenu = false;
        }
    }

    SetTextLineSpacing(menuPixel / 2);
    Vector2 yesSize = MeasureTextEx(defaultFont, "YES", fontSize, menuPixel / 2);
    DrawRectangle(yesX, buttonY, buttonWidth, buttonHeight, WHITE);
    DrawRectangle(yesX + menuPixel / 2, buttonY + menuPixel / 2, buttonWidth - menuPixel, buttonHeight - menuPixel, DARKGREEN);
    DrawText("YES", yesX + buttonWidth / 2 - yesSize.x / 2, buttonY + buttonHeight / 2 - yesSize.y / 2, fontSize, yesColor);

    Vector2 noSize = MeasureTextEx(defaultFont, "NO", fontSize, menuPixel / 2);
    DrawRectangle(noX, buttonY, buttonWidth, buttonHeight, WHITE);
    DrawRectangle(noX + menuPixel / 2, buttonY + menuPixel / 2, buttonWidth - menuPixel, buttonHeight - menuPixel, RED);
    DrawText("NO", noX + buttonWidth / 2 - noSize.x / 2, buttonY + buttonHeight / 2 - noSize.y / 2, fontSize, noColor);
}

void HandleMenu()
{
    doNOTplace = true;

    Color tBlack = {0, 0, 0, 127};
    DrawRectangle(0, 0, trueScreenWidth, trueScreenHeight, tBlack);

    DrawRectangle(trueScreenWidth / 4, trueScreenHeight / 4, trueScreenWidth / 2, trueScreenHeight / 2, WHITE);
    DrawRectangle(trueScreenWidth / 4 + menuPixel, trueScreenHeight / 4 + menuPixel, trueScreenWidth / 2 - menuPixel * 2, trueScreenHeight / 2 - menuPixel * 2, BLACK);

    if (clearMenu)
    {
        HandleClear();
        return;
    }
    else if (saveMenu || loadMenu)
    {
        HandleSaveLoad();
        return;
    }
    else if (exitMenu)
    {
        HandleExit();
        return;
    }

    int buttonWidth = trueScreenWidth / 4 - menuPixel * 6;
    int buttonHeight = trueScreenHeight / 6 - menuPixel * (16 / 3.0f);

    int column1X = trueScreenWidth / 4 + menuPixel * 4;
    int column2X = column1X + buttonWidth + menuPixel * 4;

    int row1Y = trueScreenHeight / 4 + menuPixel * 4;
    int row2Y = row1Y + buttonHeight + menuPixel * 4;
    int row3Y = row2Y + buttonHeight + menuPixel * 4;

    int selectedButton = 0;

    Color resumeOutColor = WHITE;
    Color configOutColor = WHITE;
    Color loadOutColor = WHITE;
    Color saveOutColor = WHITE;
    Color clearOutColor = WHITE;
    Color exitOutColor = WHITE;

    Color resumeColor = DARKBLUE;
    Color configColor = DARKBLUE;
    Color loadColor = DARKBLUE;
    Color saveColor = DARKBLUE;
    Color clearColor = DARKBLUE;
    Color exitColor = DARKBLUE;

    Vector2 mousePos = GetMousePosition();
    if (mousePos.x >= column1X && mousePos.x <= column1X + buttonWidth)
    {
        if (mousePos.y >= row1Y && mousePos.y <= row1Y + buttonHeight)
        {
            selectedButton = 1;
            resumeColor = DARKGREEN;
            resumeOutColor = YELLOW;
        }
        else if (mousePos.y >= row2Y && mousePos.y <= row2Y + buttonHeight)
        {
            selectedButton = 3;
            loadColor = DARKGREEN;
            loadOutColor = YELLOW;
        }
        else if (mousePos.y >= row3Y && mousePos.y <= row3Y + buttonHeight)
        {
            selectedButton = 5;
            clearColor = DARKGREEN;
            clearOutColor = YELLOW;
        }
    }
    else if (mousePos.x >= column2X && mousePos.x <= column2X + buttonWidth)
    {
        if (mousePos.y >= row1Y && mousePos.y <= row1Y + buttonHeight)
        {
            selectedButton = 2;
            configColor = DARKGREEN;
            configOutColor = YELLOW;
        }
        else if (mousePos.y >= row2Y && mousePos.y <= row2Y + buttonHeight)
        {
            selectedButton = 4;
            saveColor = DARKGREEN;
            saveOutColor = YELLOW;
        }
        else if (mousePos.y >= row3Y && mousePos.y <= row3Y + buttonHeight)
        {
            selectedButton = 6;
            exitColor = DARKGREEN;
            exitOutColor = YELLOW;
        }
    }

    DrawRectangle(column1X, row1Y, buttonWidth, buttonHeight, WHITE);
    DrawRectangle(column2X, row1Y, buttonWidth, buttonHeight, WHITE);
    DrawRectangle(column1X, row2Y, buttonWidth, buttonHeight, WHITE);
    DrawRectangle(column2X, row2Y, buttonWidth, buttonHeight, WHITE);
    DrawRectangle(column1X, row3Y, buttonWidth, buttonHeight, WHITE);
    DrawRectangle(column2X, row3Y, buttonWidth, buttonHeight, WHITE);

    DrawRectangle(column1X + menuPixel / 2, row1Y + menuPixel / 2, buttonWidth - menuPixel, buttonHeight - menuPixel, resumeColor);
    DrawRectangle(column2X + menuPixel / 2, row1Y + menuPixel / 2, buttonWidth - menuPixel, buttonHeight - menuPixel, RED);
    DrawRectangle(column1X + menuPixel / 2, row2Y + menuPixel / 2, buttonWidth - menuPixel, buttonHeight - menuPixel, loadColor);
    DrawRectangle(column2X + menuPixel / 2, row2Y + menuPixel / 2, buttonWidth - menuPixel, buttonHeight - menuPixel, saveColor);
    DrawRectangle(column1X + menuPixel / 2, row3Y + menuPixel / 2, buttonWidth - menuPixel, buttonHeight - menuPixel, clearColor);
    DrawRectangle(column2X + menuPixel / 2, row3Y + menuPixel / 2, buttonWidth - menuPixel, buttonHeight - menuPixel, exitColor);

    Font defaultFont = GetFontDefault();
    int fontSize = menuPixel * 4;
    SetTextLineSpacing(menuPixel / 2);

    Vector2 resumeSize = MeasureTextEx(defaultFont, "RESUME", fontSize, menuPixel / 2);
    DrawText("RESUME", column1X + buttonWidth / 2 - resumeSize.x / 2, row1Y + buttonHeight / 2 - resumeSize.y / 2, fontSize, resumeOutColor);

    Vector2 configSize = MeasureTextEx(defaultFont, "CONFIG", fontSize, menuPixel / 2);
    DrawText("CONFIG", column2X + buttonWidth / 2 - configSize.x / 2, row1Y + buttonHeight / 2 - configSize.y / 2, fontSize, WHITE);

    Vector2 loadSize = MeasureTextEx(defaultFont, "LOAD", fontSize, menuPixel / 2);
    DrawText("LOAD", column1X + buttonWidth / 2 - loadSize.x / 2, row2Y + buttonHeight / 2 - loadSize.y / 2, fontSize, loadOutColor);

    Vector2 saveSize = MeasureTextEx(defaultFont, "SAVE", fontSize, menuPixel / 2);
    DrawText("SAVE", column2X + buttonWidth / 2 - saveSize.x / 2, row2Y + buttonHeight / 2 - saveSize.y / 2, fontSize, saveOutColor);

    Vector2 clearSize = MeasureTextEx(defaultFont, "CLEAR", fontSize, menuPixel / 2);
    DrawText("CLEAR", column1X + buttonWidth / 2 - clearSize.x / 2, row3Y + buttonHeight / 2 - clearSize.y / 2, fontSize, clearOutColor);

    Vector2 exitSize = MeasureTextEx(defaultFont, "EXIT", fontSize, menuPixel / 2);
    DrawText("EXIT", column2X + buttonWidth / 2 - exitSize.x / 2, row3Y + buttonHeight / 2 - exitSize.y / 2, fontSize, exitOutColor);

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        switch (selectedButton)
        {
        case 1:
            menu = false;
            break;

        case 2:
            // configMenu = true;
            break;

        case 3:
            loadMenu = true;
            break;

        case 4:
            saveMenu = true;
            break;

        case 5:
            clearMenu = true;
            break;

        case 6:
            exitMenu = true;
            break;
        }
    }
}