#include "behaviours.h"

int pixelSize = 12;
int trueScreenWidth = 1920;
int trueScreenHeight = 1080;
int canvasHeight = 135;
int screenWidth;
int screenHeight;
int screenPosX;
int screenPosY;
int screenPosZ;

int fps = 120;
int tps = 20;
int tpf;
float bezierK;

Position right = {1, 0, 0};
Position left = {-1, 0, 0};
Position down = {0, 1, 0};
Position up = {0, -1, 0};
Position forwards = {0, 0, 1};
Position backwards = {0, 0, -1};
Position posToIgnore = {INT_MAX, INT_MAX, INT_MAX};

Pixel *pixels = NULL;
Pixel *selectionPixels = NULL;
Generator *generators = NULL;
Generator *postGens = NULL;
Modifier *modifiers = NULL;
Modifier *oldMods = NULL;
ModKeyHash *modKeys = NULL;
PixelBehaviour behaviours[PixelTypeCount];

void AddPixel(Position pos, PixelType type, Direction dir)
{
    Pixel *newPixel;
    HASH_FIND(hh, pixels, &pos, sizeof(Position), newPixel);

    if (newPixel == NULL)
    {
        newPixel = (Pixel *)malloc(sizeof *newPixel);
        newPixel->key = pos;
        HASH_ADD(hh, pixels, key, sizeof(Position), newPixel);
    }

    Generator *newGen = GetGenerator(pos, newPixel->type);
    if (newGen != NULL)
    {
        if (newPixel->type == WireInverter)
            HASH_DEL(postGens, newGen);
        else
            HASH_DEL(generators, newGen);
    }

    if (behaviours[type].isGen)
    {
        newGen = (Generator *)malloc(sizeof *newGen);
        newGen->key = pos;
        if (type == WireInverter)
            HASH_ADD(hh, postGens, key, sizeof(Position), newGen);
        else
            HASH_ADD(hh, generators, key, sizeof(Position), newGen);
        newGen->type = type;
    }

    if (!behaviours[type].isMod)
    {
        ModKeyHash *modKeysItem;
        HASH_FIND(hh, modKeys, &pos, sizeof(Position), modKeysItem);
        if (modKeysItem != NULL)
        {
            for (int i = 0; i < modKeysItem->count; i++)
            {
                Modifier *oldMod;
                HASH_FIND(hh, oldMods, &modKeysItem->modKeys[i], sizeof(ModKey), oldMod);
                if (oldMod != NULL)
                    HASH_DEL(oldMods, oldMod);
            }
        }
    }

    newPixel->type = type;
    newPixel->dir = dir;

    newPixel->red = 0;
    newPixel->green = 0;
    newPixel->blue = 0;
    newPixel->extraRed = 0;
    newPixel->extraGreen = 0;
    newPixel->extraBlue = 0;
}

void AddMod(Position pos, Position genPos)
{
    ModKey modKey = {pos, genPos};
    Modifier *newMod;
    HASH_FIND(hh, modifiers, &modKey, sizeof(ModKey), newMod);
    if (newMod != NULL)
        return;

    newMod = (Modifier *)malloc(sizeof *newMod);
    newMod->key = modKey;
    HASH_ADD(hh, modifiers, key, sizeof(ModKey), newMod);

    ModKeyHash *modKeyItem;
    HASH_FIND(hh, modKeys, &pos, sizeof(Position), modKeyItem);
    if (modKeyItem == NULL)
    {
        modKeyItem = (ModKeyHash *)malloc(sizeof *modKeyItem);
        modKeyItem->key = pos;
        modKeyItem->count = 1;
        modKeyItem->modKeys = (ModKey *)malloc(sizeof(ModKey) * modKeyItem->count);
        modKeyItem->modKeys[0] = modKey;
        HASH_ADD(hh, modKeys, key, sizeof(Position), modKeyItem);
    }
    else
    {
        modKeyItem->count++;
        modKeyItem->modKeys = (ModKey *)realloc(modKeyItem->modKeys, sizeof(ModKey) * modKeyItem->count);
        modKeyItem->modKeys[modKeyItem->count - 1] = modKey;
    }
}

Pixel *GetPixel(Position pos)
{
    Pixel *pixel;
    HASH_FIND(hh, pixels, &pos, sizeof(Position), pixel);
    return pixel;
}

Generator *GetGenerator(Position pos, PixelType type)
{
    Generator *generator;
    if (type == WireInverter)
        HASH_FIND(hh, postGens, &pos, sizeof(Position), generator);
    else
        HASH_FIND(hh, generators, &pos, sizeof(Position), generator);
    return generator;
}

void RemovePixel(Position pos)
{
    Pixel *pixel = GetPixel(pos);
    if (pixel != NULL)
        HASH_DEL(pixels, pixel);
    else
        return;

    Generator *generator = GetGenerator(pos, pixel->type);
    if (generator != NULL)
    {
        if (pixel->type == WireInverter)
            HASH_DEL(postGens, generator);
        else
            HASH_DEL(generators, generator);
    }

    if (behaviours[pixel[0].type].isMod)
    {
        ModKeyHash *modKeysItem;
        HASH_FIND(hh, modKeys, &pos, sizeof(Position), modKeysItem);
        if (modKeysItem != NULL)
        {
            for (int i = 0; i < modKeysItem->count; i++)
            {
                Modifier *oldMod;
                HASH_FIND(hh, oldMods, &modKeysItem->modKeys[i], sizeof(ModKey), oldMod);
                if (oldMod != NULL)
                    HASH_DEL(oldMods, oldMod);
            }
        }
    }
}

void DrawPixelBehaviour(Pixel pixel)
{
    behaviours[pixel.type].draw(pixel);
}

void ExecutePixelBehaviour(Pixel *pixel, Position genPos)
{
    behaviours[pixel->type].behaviour(pixel, genPos);
}

void ExecuteGeneratorBehaviour(Generator gen)
{
    switch (gen.type)
    {
    case WireInverter:
        Pixel *inverter = GetPixel(gen.key);

        if (inverter->extraRed + inverter->extraGreen + inverter->extraBlue != 0)
            break;

        PixelBehaviourInverter(inverter, gen.key);
        break;

    case GeneratorWhite:
        Color white = {255, 255, 255, 255};
        PixelBehaviourGenerator(gen, white);
        break;

    case GeneratorRed:
        Color red = {255, 0, 0, 255};
        PixelBehaviourGenerator(gen, red);
        break;

    case GeneratorGreen:
        Color green = {0, 255, 0, 255};
        PixelBehaviourGenerator(gen, green);
        break;

    case GeneratorBlue:
        Color blue = {0, 0, 255, 255};
        PixelBehaviourGenerator(gen, blue);
        break;

    case Storage:
        Pixel *storage = GetPixel(gen.key);
        Color varColor = {storage->red, storage->green, storage->blue, 255};
        PixelBehaviourGenerator(gen, varColor);
        break;

    default:
        printf("What are you doing\n");
        break;
    }
}

//--------Utilities--------//
Position RotateDirection(Position pos, Direction dir)
{
    Position newPos;
    switch (dir)
    {
    case Right:
        newPos.x = pos.x;
        newPos.y = pos.y;
        break;
    case Left:
        newPos.x = -pos.x;
        newPos.y = -pos.y;
        break;
    case Down:
        newPos.x = -pos.y;
        newPos.y = pos.x;
        break;
    case Up:
        newPos.x = pos.y;
        newPos.y = -pos.x;
        break;
    default:
        break;
    }
    newPos.z = pos.z;
    return newPos;
}

Direction PosToDir(Position pos)
{
    if (pos.x == 1)
        return Right;
    if (pos.x == -1)
        return Left;

    if (pos.y == 1)
        return Down;
    if (pos.y == -1)
        return Up;

    if (pos.z == 1)
        return Forwards;
    if (pos.z == -1)
        return Backwards;

    return Right;
}

Vector2 *GetCurvePoints(Position pos, Position rotation, bool reverse)
{
    Vector2 *curvePoints;
    curvePoints = (Vector2 *)malloc(sizeof(Vector2) * 4);

    int absX = abs(rotation.x);
    int absY = abs(rotation.y);

    float x1;
    float y1;
    float x2;
    float y2;
    float x3;
    float y3;
    float x4;
    float y4;

    if (reverse)
    {
        x1 = (pos.x - screenPosX + (1 + rotation.x) / 2.0f) * pixelSize;
        y1 = (pos.y - screenPosY + (1 + rotation.y) / 2.0f) * pixelSize;
        x2 = (pos.x - screenPosX + absY / 2.0f + ((bezierK - 0.5f) * copysign(1.0f, -rotation.x) + 0.5f) * absX) * pixelSize;
        y2 = (pos.y - screenPosY + absX / 2.0f + ((bezierK - 0.5f) * copysign(1.0f, -rotation.y) + 0.5f) * absY) * pixelSize;
        x3 = (pos.x - screenPosX + absX / 2.0f + ((bezierK - 0.5f) * copysign(1.0f, -rotation.y) + 0.5f) * absY) * pixelSize;
        y3 = (pos.y - screenPosY + absY / 2.0f + ((bezierK - 0.5f) * copysign(1.0f, rotation.x) + 0.5f) * absX) * pixelSize;
        x4 = (pos.x - screenPosX + (1 + rotation.y) / 2.0f) * pixelSize;
        y4 = (pos.y - screenPosY + (1 - rotation.x) / 2.0f) * pixelSize;
    }
    else
    {
        x1 = (pos.x - screenPosX + (1 - rotation.y) / 2.0f) * pixelSize;
        y1 = (pos.y - screenPosY + (1 + rotation.x) / 2.0f) * pixelSize;
        x2 = (pos.x - screenPosX + absX / 2.0f + ((bezierK - 0.5f) * copysign(1.0f, rotation.y) + 0.5f) * absY) * pixelSize;
        y2 = (pos.y - screenPosY + absY / 2.0f + ((bezierK - 0.5f) * copysign(1.0f, -rotation.x) + 0.5f) * absX) * pixelSize;
        x3 = (pos.x - screenPosX + absY / 2.0f + ((bezierK - 0.5f) * copysign(1.0f, -rotation.x) + 0.5f) * absX) * pixelSize;
        y3 = (pos.y - screenPosY + absX / 2.0f + ((bezierK - 0.5f) * copysign(1.0f, -rotation.y) + 0.5f) * absY) * pixelSize;
        x4 = (pos.x - screenPosX + (1 + rotation.x) / 2.0f) * pixelSize;
        y4 = (pos.y - screenPosY + (1 + rotation.y) / 2.0f) * pixelSize;
    }

    Vector2 p1 = {x1, y1};
    Vector2 c2 = {x2, y2};
    Vector2 c3 = {x3, y3};
    Vector2 p4 = {x4, y4};

    curvePoints[0] = p1;
    curvePoints[1] = c2;
    curvePoints[2] = c3;
    curvePoints[3] = p4;

    return curvePoints;
}

void PixelDrawTriangle(Position pos, Position rotation, Color color)
{
    Vector2 p1 = {(pos.x - screenPosX + ((rotation.x + 1) / 2.0f)) * pixelSize + rotation.x * 0.1f, (pos.y - screenPosY + ((rotation.y + 1) / 2.0f)) * pixelSize + rotation.y * 0.1f};
    Vector2 p2 = {(pos.x - screenPosX + (rotation.x + rotation.y + 2) / 4.0f) * pixelSize + rotation.x * 0.1f, (pos.y - screenPosY + (-rotation.x + rotation.y + 2) / 4.0f) * pixelSize + rotation.y * 0.1f};
    Vector2 p3 = {(pos.x - screenPosX + (rotation.x - rotation.y + 2) / 4.0f) * pixelSize + rotation.x * 0.1f, (pos.y - screenPosY + (rotation.x + rotation.y + 2) / 4.0f) * pixelSize + rotation.y * 0.1f};
    DrawTriangle(p1, p2, p3, color);
}

//--------Draw Behaviours--------//
void PixelDrawBulb(Pixel pixel)
{
    Color color = {pixel.red, pixel.green, pixel.blue, 255};
    if (color.r == 0 && color.g == 0 && color.b == 0)
    {
        DrawRectangle((pixel.key.x - screenPosX) * pixelSize, (pixel.key.y - screenPosY) * pixelSize, pixelSize, pixelSize, BLACK);
        DrawRectangleLines((pixel.key.x - screenPosX) * pixelSize + 1, (pixel.key.y - screenPosY) * pixelSize + 1, pixelSize - 1, pixelSize - 1, WHITE);
    }
    else
        DrawRectangle((pixel.key.x - screenPosX) * pixelSize, (pixel.key.y - screenPosY) * pixelSize, pixelSize, pixelSize, color);
}

void PixelDrawGeneratorWhite(Pixel pixel)
{
    Color color = {255, 255, 255, 255};
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize, (pixel.key.y - screenPosY) * pixelSize, pixelSize, pixelSize, WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + 1, (pixel.key.y - screenPosY) * pixelSize + 1, pixelSize - 2, pixelSize - 2, color);
}

void PixelDrawGeneratorRed(Pixel pixel)
{
    Color color = {255, 0, 0, 255};
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize, (pixel.key.y - screenPosY) * pixelSize, pixelSize, pixelSize, WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + 1, (pixel.key.y - screenPosY) * pixelSize + 1, pixelSize - 2, pixelSize - 2, color);
}

void PixelDrawGeneratorGreen(Pixel pixel)
{
    Color color = {0, 255, 0, 255};
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize, (pixel.key.y - screenPosY) * pixelSize, pixelSize, pixelSize, WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + 1, (pixel.key.y - screenPosY) * pixelSize + 1, pixelSize - 2, pixelSize - 2, color);
}

void PixelDrawGeneratorBlue(Pixel pixel)
{
    Color color = {0, 0, 255, 255};
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize, (pixel.key.y - screenPosY) * pixelSize, pixelSize, pixelSize, WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + 1, (pixel.key.y - screenPosY) * pixelSize + 1, pixelSize - 2, pixelSize - 2, color);
}

void PixelDrawWire(Pixel pixel)
{
    Color color = {pixel.red, pixel.green, pixel.blue, 255};
    Position rotatedPos = RotateDirection(right, pixel.dir);

    int absX = abs(rotatedPos.x);
    int absY = abs(rotatedPos.y);
    int borderOffset = (int)floorf(pixelSize / 6.0f);

    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset * absY, (pixel.key.y - screenPosY) * pixelSize + borderOffset * absX, pixelSize - absY * (borderOffset * 2 - 1), pixelSize - absX * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1) * absY, (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1) * absX, pixelSize - absY * (borderOffset * 2 + 1), pixelSize - absX * (borderOffset * 2 + 1), color);
    PixelDrawTriangle(pixel.key, rotatedPos, WHITE);
}

void PixelDrawWireCurveR(Pixel pixel)
{
    Color color = {pixel.red, pixel.green, pixel.blue, 255};
    Position rotatedPos = RotateDirection(right, pixel.dir);
    int borderOffset = (int)floorf(pixelSize / 6.0f);

    Vector2 *curvePoints = GetCurvePoints(pixel.key, rotatedPos, false);
    DrawSplineBezierCubic(curvePoints, 4, pixelSize - borderOffset * 2 + 1, WHITE);
    DrawSplineBezierCubic(curvePoints, 4, pixelSize - borderOffset * 2 - 1, color);
    PixelDrawTriangle(pixel.key, rotatedPos, WHITE);
}

void PixelDrawWireCurveL(Pixel pixel)
{
    Color color = {pixel.red, pixel.green, pixel.blue, 255};
    Position rotatedPos = RotateDirection(right, pixel.dir);
    int borderOffset = (int)floorf(pixelSize / 6.0f);

    Vector2 *curvePoints = GetCurvePoints(pixel.key, rotatedPos, true);
    DrawSplineBezierCubic(curvePoints, 4, pixelSize - borderOffset * 2 + 1, WHITE);
    DrawSplineBezierCubic(curvePoints, 4, pixelSize - borderOffset * 2 - 1, color);
    PixelDrawTriangle(pixel.key, rotatedPos, WHITE);
}

void PixelDrawWireCloner(Pixel pixel)
{
    Color color = {pixel.red, pixel.green, pixel.blue, 255};
    Position rotatedPos = RotateDirection(right, pixel.dir);
    Position rightPos = RotateDirection(down, pixel.dir);
    Position leftPos = RotateDirection(up, pixel.dir);

    int absX = abs(rotatedPos.x);
    int absY = abs(rotatedPos.y);
    int borderOffset = (int)floorf(pixelSize / 6.0f);

    DrawRectangle((pixel.key.x - screenPosX - copysignf(0.25f, rotatedPos.x) + 0.25f) * pixelSize + borderOffset * absY, (pixel.key.y - screenPosY - copysignf(0.25f, rotatedPos.y) + 0.25f) * pixelSize + borderOffset * absX, pixelSize * (1 - absX / 2.0f) - absY * (borderOffset * 2 - 1), pixelSize * (1 - absY / 2.0f) - absX * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX - copysignf(0.25f, rotatedPos.x) + 0.25f) * pixelSize + (borderOffset + 1) * absY, (pixel.key.y - screenPosY - copysignf(0.25f, rotatedPos.y) + 0.25f) * pixelSize + (borderOffset + 1) * absX, pixelSize * (1 - absX / 2.0f) - absY * (borderOffset * 2 + 1), pixelSize * (1 - absY / 2.0f) - absX * (borderOffset * 2 + 1), color);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset * absX, (pixel.key.y - screenPosY) * pixelSize + borderOffset * absY, pixelSize - absX * (borderOffset * 2 - 1), pixelSize - absY * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1) * absX, (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1) * absY, pixelSize - absX * (borderOffset * 2 + 1), pixelSize - absY * (borderOffset * 2 + 1), color);
    PixelDrawTriangle(pixel.key, rightPos, WHITE);
    PixelDrawTriangle(pixel.key, leftPos, WHITE);
}

void PixelDrawWireClonerR(Pixel pixel)
{
    Color color = {pixel.red, pixel.green, pixel.blue, 255};
    Position rotatedPos = RotateDirection(right, pixel.dir);
    Position rightPos = RotateDirection(down, pixel.dir);

    int absX = abs(rotatedPos.x);
    int absY = abs(rotatedPos.y);
    int borderOffset = (int)floorf(pixelSize / 6.0f);

    int width = pixelSize * (1 - absY / 2.0f) - absX * (borderOffset * 2 - 1) + borderOffset * 2 * absY;
    int height = pixelSize * (1 - absX / 2.0f) - absY * (borderOffset * 2 - 1) + borderOffset * 2 * absX;
    int cWidth = pixelSize * (1 - absY / 2.0f) - absX * (borderOffset * 2 + 1) + borderOffset * 2 * absY;
    int cHeight = pixelSize * (1 - absX / 2.0f) - absY * (borderOffset * 2 + 1) + borderOffset * 2 * absX;

    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset * absY, (pixel.key.y - screenPosY) * pixelSize + borderOffset * absX, pixelSize - absY * (borderOffset * 2 - 1), pixelSize - absX * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1) * absY, (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1) * absX, pixelSize - absY * (borderOffset * 2 + 1), pixelSize - absX * (borderOffset * 2 + 1), color);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset * absX - copysign((pixelSize - width + 1) / 2.0f, -rightPos.x) + (pixelSize - width + 1) / 2.0f, (pixel.key.y - screenPosY) * pixelSize + borderOffset * absY - copysign((pixelSize - height + 1) / 2.0f, -rightPos.y) + (pixelSize - height + 1) / 2.0f, width, height, WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1) * absX - copysign((pixelSize - cWidth + 1) / 2.0f, -rightPos.x) + (pixelSize - cWidth + 1) / 2.0f, (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1) * absY - copysign((pixelSize - cHeight + 1) / 2.0f, -rightPos.y) + (pixelSize - cHeight + 1) / 2.0f, cWidth, cHeight, color);
    DrawRectangle((pixel.key.x - screenPosX + copysignf(0.25f, rotatedPos.x) - 0.25f + absX / 2.0f) * pixelSize + (borderOffset + 1) * absY, (pixel.key.y - screenPosY + copysignf(0.25f, rotatedPos.y) - 0.25f + absY / 2.0f) * pixelSize + (borderOffset + 1) * absX, pixelSize * (1 - absX / 2.0f) - absY * (borderOffset * 2 + 1), pixelSize * (1 - absY / 2.0f) - absX * (borderOffset * 2 + 1), color);
    PixelDrawTriangle(pixel.key, rotatedPos, WHITE);
    PixelDrawTriangle(pixel.key, rightPos, WHITE);
}

void PixelDrawWireClonerL(Pixel pixel)
{
    Color color = {pixel.red, pixel.green, pixel.blue, 255};
    Position rotatedPos = RotateDirection(right, pixel.dir);
    Position leftPos = RotateDirection(up, pixel.dir);

    int absX = abs(rotatedPos.x);
    int absY = abs(rotatedPos.y);
    int borderOffset = (int)floorf(pixelSize / 6.0f);

    int width = pixelSize * (1 - absY / 2.0f) - absX * (borderOffset * 2 - 1) + borderOffset * 2 * absY;
    int height = pixelSize * (1 - absX / 2.0f) - absY * (borderOffset * 2 - 1) + borderOffset * 2 * absX;
    int cWidth = pixelSize * (1 - absY / 2.0f) - absX * (borderOffset * 2 + 1) + borderOffset * 2 * absY;
    int cHeight = pixelSize * (1 - absX / 2.0f) - absY * (borderOffset * 2 + 1) + borderOffset * 2 * absX;

    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset * absY, (pixel.key.y - screenPosY) * pixelSize + borderOffset * absX, pixelSize - absY * (borderOffset * 2 - 1), pixelSize - absX * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1) * absY, (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1) * absX, pixelSize - absY * (borderOffset * 2 + 1), pixelSize - absX * (borderOffset * 2 + 1), color);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset * absX - copysign((pixelSize - width + 1) / 2.0f, -leftPos.x) + (pixelSize - width + 1) / 2.0f, (pixel.key.y - screenPosY) * pixelSize + borderOffset * absY - copysign((pixelSize - height + 1) / 2.0f, -leftPos.y) + (pixelSize - height + 1) / 2.0f, width, height, WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1) * absX - copysign((pixelSize - cWidth + 1) / 2.0f, -leftPos.x) + (pixelSize - cWidth + 1) / 2.0f, (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1) * absY - copysign((pixelSize - cHeight + 1) / 2.0f, -leftPos.y) + (pixelSize - cHeight + 1) / 2.0f, cWidth, cHeight, color);
    DrawRectangle((pixel.key.x - screenPosX + copysignf(0.25f, rotatedPos.x) - 0.25f + absX / 2.0f) * pixelSize + (borderOffset + 1) * absY, (pixel.key.y - screenPosY + copysignf(0.25f, rotatedPos.y) - 0.25f + absY / 2.0f) * pixelSize + (borderOffset + 1) * absX, pixelSize * (1 - absX / 2.0f) - absY * (borderOffset * 2 + 1), pixelSize * (1 - absY / 2.0f) - absX * (borderOffset * 2 + 1), color);
    PixelDrawTriangle(pixel.key, rotatedPos, WHITE);
    PixelDrawTriangle(pixel.key, leftPos, WHITE);
}

void PixelDrawWireClonerAll(Pixel pixel)
{
    Color color = {pixel.red, pixel.green, pixel.blue, 255};
    Position rotatedPos = RotateDirection(right, pixel.dir);

    int absX = abs(rotatedPos.x);
    int absY = abs(rotatedPos.y);
    int borderOffset = (int)floorf(pixelSize / 6.0f);

    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset * absY, (pixel.key.y - screenPosY) * pixelSize + borderOffset * absX, pixelSize - absY * (borderOffset * 2 - 1), pixelSize - absX * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1) * absY, (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1) * absX, pixelSize - absY * (borderOffset * 2 + 1), pixelSize - absX * (borderOffset * 2 + 1), color);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset * absX, (pixel.key.y - screenPosY) * pixelSize + borderOffset * absY, pixelSize - absX * (borderOffset * 2 - 1), pixelSize - absY * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1) * absX, (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1) * absY, pixelSize - absX * (borderOffset * 2 + 1), pixelSize - absY * (borderOffset * 2 + 1), color);
    DrawRectangle((pixel.key.x - screenPosX + copysignf(0.25f, rotatedPos.x) - 0.25f + absX / 2.0f) * pixelSize + (borderOffset + 1) * absY, (pixel.key.y - screenPosY + copysignf(0.25f, rotatedPos.y) - 0.25f + absY / 2.0f) * pixelSize + (borderOffset + 1) * absX, pixelSize * (1 - absX / 2.0f) - absY * (borderOffset * 2 + 1), pixelSize * (1 - absY / 2.0f) - absX * (borderOffset * 2 + 1), color);
    PixelDrawTriangle(pixel.key, rotatedPos, WHITE);
    PixelDrawTriangle(pixel.key, RotateDirection(down, pixel.dir), WHITE);
    PixelDrawTriangle(pixel.key, RotateDirection(up, pixel.dir), WHITE);
}

void PixelDrawWireSplitter(Pixel pixel)
{
    Color color = {pixel.red, pixel.green, pixel.blue, 255};
    Position rotatedPos = RotateDirection(right, pixel.dir);
    Position rightPos = RotateDirection(down, pixel.dir);
    Position leftPos = RotateDirection(up, pixel.dir);

    int absX = abs(rotatedPos.x);
    int absY = abs(rotatedPos.y);
    int borderOffset = (int)floorf(pixelSize / 6.0f);

    DrawRectangle((pixel.key.x - screenPosX - copysignf(0.25f, rotatedPos.x) + 0.25f) * pixelSize + borderOffset * absY, (pixel.key.y - screenPosY - copysignf(0.25f, rotatedPos.y) + 0.25f) * pixelSize + borderOffset * absX, pixelSize * (1 - absX / 2.0f) - absY * (borderOffset * 2 - 1), pixelSize * (1 - absY / 2.0f) - absX * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset * absX, (pixel.key.y - screenPosY) * pixelSize + borderOffset * absY, pixelSize - absX * (borderOffset * 2 - 1), pixelSize - absY * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX - copysignf(0.25f, rotatedPos.x) + 0.25f) * pixelSize + (borderOffset + 1) * absY, (pixel.key.y - screenPosY - copysignf(0.25f, rotatedPos.y) + 0.25f) * pixelSize + (borderOffset + 1) * absX, pixelSize * (1 - absX / 2.0f) - absY * (borderOffset * 2 + 1), pixelSize * (1 - absY / 2.0f) - absX * (borderOffset * 2 + 1), color);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1) * absX, (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1) * absY, pixelSize - absX * (borderOffset * 2 + 1), pixelSize - absY * (borderOffset * 2 + 1), color);
    PixelDrawTriangle(pixel.key, rightPos, WHITE);
    PixelDrawTriangle(pixel.key, leftPos, WHITE);
}

void PixelDrawWireSplitterR(Pixel pixel)
{
    Color color = {pixel.red, pixel.green, pixel.blue, 255};
    Position rotatedPos = RotateDirection(right, pixel.dir);
    Position rightPos = RotateDirection(down, pixel.dir);

    int absX = abs(rotatedPos.x);
    int absY = abs(rotatedPos.y);
    int borderOffset = (int)floorf(pixelSize / 6.0f);

    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset * absY, (pixel.key.y - screenPosY) * pixelSize + borderOffset * absX, pixelSize - absY * (borderOffset * 2 - 1), pixelSize - absX * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX - copysignf(0.25f, -rightPos.x) + 0.25f) * pixelSize + borderOffset * absX, (pixel.key.y - screenPosY - copysignf(0.25f, -rightPos.y) + 0.25f) * pixelSize + borderOffset * absY, pixelSize * (1 - absY / 2.0f) - absX * (borderOffset * 2 - 1), pixelSize * (1 - absX / 2.0f) - absY * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1) * absY, (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1) * absX, pixelSize - absY * (borderOffset * 2 + 1), pixelSize - absX * (borderOffset * 2 + 1), color);
    DrawRectangle((pixel.key.x - screenPosX - copysignf(0.25f, -rightPos.x) + 0.25f) * pixelSize + (borderOffset + 1) * absX, (pixel.key.y - screenPosY - copysignf(0.25f, -rightPos.y) + 0.25f) * pixelSize + (borderOffset + 1) * absY, pixelSize * (1 - absY / 2.0f) - absX * (borderOffset * 2 + 1), pixelSize * (1 - absX / 2.0f) - absY * (borderOffset * 2 + 1), color);
    PixelDrawTriangle(pixel.key, rotatedPos, WHITE);
    PixelDrawTriangle(pixel.key, rightPos, WHITE);
}

void PixelDrawWireSplitterL(Pixel pixel)
{
    Color color = {pixel.red, pixel.green, pixel.blue, 255};
    Position rotatedPos = RotateDirection(right, pixel.dir);
    Position leftPos = RotateDirection(up, pixel.dir);

    int absX = abs(rotatedPos.x);
    int absY = abs(rotatedPos.y);
    int borderOffset = (int)floorf(pixelSize / 6.0f);

    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset * absY, (pixel.key.y - screenPosY) * pixelSize + borderOffset * absX, pixelSize - absY * (borderOffset * 2 - 1), pixelSize - absX * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX - copysignf(0.25f, -leftPos.x) + 0.25f) * pixelSize + borderOffset * absX, (pixel.key.y - screenPosY - copysignf(0.25f, -leftPos.y) + 0.25f) * pixelSize + borderOffset * absY, pixelSize * (1 - absY / 2.0f) - absX * (borderOffset * 2 - 1), pixelSize * (1 - absX / 2.0f) - absY * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1) * absY, (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1) * absX, pixelSize - absY * (borderOffset * 2 + 1), pixelSize - absX * (borderOffset * 2 + 1), color);
    DrawRectangle((pixel.key.x - screenPosX - copysignf(0.25f, -leftPos.x) + 0.25f) * pixelSize + (borderOffset + 1) * absX, (pixel.key.y - screenPosY - copysignf(0.25f, -leftPos.y) + 0.25f) * pixelSize + (borderOffset + 1) * absY, pixelSize * (1 - absY / 2.0f) - absX * (borderOffset * 2 + 1), pixelSize * (1 - absX / 2.0f) - absY * (borderOffset * 2 + 1), color);
    PixelDrawTriangle(pixel.key, rotatedPos, WHITE);
    PixelDrawTriangle(pixel.key, leftPos, WHITE);
}

void PixelDrawWireSplitterAll(Pixel pixel)
{
    Color color = {pixel.red, pixel.green, pixel.blue, 255};
    Position rotatedPos = RotateDirection(right, pixel.dir);

    int absX = abs(rotatedPos.x);
    int absY = abs(rotatedPos.y);
    int borderOffset = (int)floorf(pixelSize / 6.0f);

    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset * absX, (pixel.key.y - screenPosY) * pixelSize + borderOffset * absY, pixelSize - absX * (borderOffset * 2 - 1), pixelSize - absY * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset * absY, (pixel.key.y - screenPosY) * pixelSize + borderOffset * absX, pixelSize - absY * (borderOffset * 2 - 1), pixelSize - absX * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1) * absX, (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1) * absY, pixelSize - absX * (borderOffset * 2 + 1), pixelSize - absY * (borderOffset * 2 + 1), color);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1) * absY, (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1) * absX, pixelSize - absY * (borderOffset * 2 + 1), pixelSize - absX * (borderOffset * 2 + 1), color);
    PixelDrawTriangle(pixel.key, rotatedPos, WHITE);
    PixelDrawTriangle(pixel.key, RotateDirection(down, pixel.dir), WHITE);
    PixelDrawTriangle(pixel.key, RotateDirection(up, pixel.dir), WHITE);
}

void PixelDrawWireRGBSplitter(Pixel pixel)
{
    Color color = {pixel.red, pixel.green, pixel.blue, 255};
    Position rotatedPos = RotateDirection(right, pixel.dir);

    int absX = abs(rotatedPos.x);
    int absY = abs(rotatedPos.y);
    int borderOffset = (int)floorf(pixelSize / 6.0f);

    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset * absX, (pixel.key.y - screenPosY) * pixelSize + borderOffset * absY, pixelSize - absX * (borderOffset * 2 - 1), pixelSize - absY * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset * absY, (pixel.key.y - screenPosY) * pixelSize + borderOffset * absX, pixelSize - absY * (borderOffset * 2 - 1), pixelSize - absX * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1) * absX, (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1) * absY, pixelSize - absX * (borderOffset * 2 + 1), pixelSize - absY * (borderOffset * 2 + 1), color);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1) * absY, (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1) * absX, pixelSize - absY * (borderOffset * 2 + 1), pixelSize - absX * (borderOffset * 2 + 1), color);

    Color red = {255, 0, 0, 255};
    Color green = {0, 255, 0, 255};
    Color blue = {0, 0, 255, 255};
    PixelDrawTriangle(pixel.key, rotatedPos, green);
    PixelDrawTriangle(pixel.key, RotateDirection(down, pixel.dir), blue);
    PixelDrawTriangle(pixel.key, RotateDirection(up, pixel.dir), red);
}

void PixelDrawWireCombiner(Pixel pixel)
{
    Color color = {pixel.red, pixel.green, pixel.blue, 255};
    Position rotatedPos = RotateDirection(right, pixel.dir);

    int absX = abs(rotatedPos.x);
    int absY = abs(rotatedPos.y);
    int borderOffset = (int)floorf(pixelSize / 6.0f);

    DrawRectangle((pixel.key.x - screenPosX + copysignf(0.25f, rotatedPos.x) - 0.25f + absX / 2.0f) * pixelSize + borderOffset * absY, (pixel.key.y - screenPosY + copysignf(0.25f, rotatedPos.y) - 0.25f + absY / 2.0f) * pixelSize + borderOffset * absX, pixelSize * (1 - absX / 2.0f) - absY * (borderOffset * 2 - 1), pixelSize * (1 - absY / 2.0f) - absX * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset * absX, (pixel.key.y - screenPosY) * pixelSize + borderOffset * absY, pixelSize - absX * (borderOffset * 2 - 1), pixelSize - absY * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX + copysignf(0.25f, rotatedPos.x) - 0.25f + absX / 2.0f) * pixelSize + (borderOffset + 1) * absY, (pixel.key.y - screenPosY + copysignf(0.25f, rotatedPos.y) - 0.25f + absY / 2.0f) * pixelSize + (borderOffset + 1) * absX, pixelSize * (1 - absX / 2.0f) - absY * (borderOffset * 2 + 1), pixelSize * (1 - absY / 2.0f) - absX * (borderOffset * 2 + 1), color);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1) * absX, (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1) * absY, pixelSize - absX * (borderOffset * 2 + 1), pixelSize - absY * (borderOffset * 2 + 1), color);
    PixelDrawTriangle(pixel.key, rotatedPos, WHITE);
}

void PixelDrawWireCombinerR(Pixel pixel)
{
    Color color = {pixel.red, pixel.green, pixel.blue, 255};
    Position rotatedPos = RotateDirection(right, pixel.dir);

    int absX = abs(rotatedPos.x);
    int absY = abs(rotatedPos.y);
    int borderOffset = (int)floorf(pixelSize / 6.0f);

    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset * absY, (pixel.key.y - screenPosY) * pixelSize + borderOffset * absX, pixelSize - absY * (borderOffset * 2 - 1), pixelSize - absX * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX - copysignf(0.25f, rotatedPos.y) + 0.25f) * pixelSize + borderOffset * absX, (pixel.key.y - screenPosY - copysignf(0.25f, -rotatedPos.x) + 0.25f) * pixelSize + borderOffset * absY, pixelSize * (1 - absY / 2.0f) - absX * (borderOffset * 2 - 1), pixelSize * (1 - absX / 2.0f) - absY * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1) * absY, (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1) * absX, pixelSize - absY * (borderOffset * 2 + 1), pixelSize - absX * (borderOffset * 2 + 1), color);
    DrawRectangle((pixel.key.x - screenPosX - copysignf(0.25f, rotatedPos.y) + 0.25f) * pixelSize + (borderOffset + 1) * absX, (pixel.key.y - screenPosY - copysignf(0.25f, -rotatedPos.x) + 0.25f) * pixelSize + (borderOffset + 1) * absY, pixelSize * (1 - absY / 2.0f) - absX * (borderOffset * 2 + 1), pixelSize * (1 - absX / 2.0f) - absY * (borderOffset * 2 + 1), color);
    PixelDrawTriangle(pixel.key, rotatedPos, WHITE);
}

void PixelDrawWireCombinerL(Pixel pixel)
{
    Color color = {pixel.red, pixel.green, pixel.blue, 255};
    Position rotatedPos = RotateDirection(right, pixel.dir);

    int absX = abs(rotatedPos.x);
    int absY = abs(rotatedPos.y);
    int borderOffset = (int)floorf(pixelSize / 6.0f);

    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset * absY, (pixel.key.y - screenPosY) * pixelSize + borderOffset * absX, pixelSize - absY * (borderOffset * 2 - 1), pixelSize - absX * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX - copysignf(0.25f, -rotatedPos.y) + 0.25f) * pixelSize + borderOffset * absX, (pixel.key.y - screenPosY - copysignf(0.25f, rotatedPos.x) + 0.25f) * pixelSize + borderOffset * absY, pixelSize * (1 - absY / 2.0f) - absX * (borderOffset * 2 - 1), pixelSize * (1 - absX / 2.0f) - absY * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1) * absY, (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1) * absX, pixelSize - absY * (borderOffset * 2 + 1), pixelSize - absX * (borderOffset * 2 + 1), color);
    DrawRectangle((pixel.key.x - screenPosX - copysignf(0.25f, -rotatedPos.y) + 0.25f) * pixelSize + (borderOffset + 1) * absX, (pixel.key.y - screenPosY - copysignf(0.25f, rotatedPos.x) + 0.25f) * pixelSize + (borderOffset + 1) * absY, pixelSize * (1 - absY / 2.0f) - absX * (borderOffset * 2 + 1), pixelSize * (1 - absX / 2.0f) - absY * (borderOffset * 2 + 1), color);
    PixelDrawTriangle(pixel.key, rotatedPos, WHITE);
}

void PixelDrawWireCombinerAll(Pixel pixel)
{
    Color color = {pixel.red, pixel.green, pixel.blue, 255};
    Position rotatedPos = RotateDirection(right, pixel.dir);

    int absX = abs(rotatedPos.x);
    int absY = abs(rotatedPos.y);
    int borderOffset = (int)floorf(pixelSize / 6.0f);

    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset * absX, (pixel.key.y - screenPosY) * pixelSize + borderOffset * absY, pixelSize - absX * (borderOffset * 2 - 1), pixelSize - absY * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset * absY, (pixel.key.y - screenPosY) * pixelSize + borderOffset * absX, pixelSize - absY * (borderOffset * 2 - 1), pixelSize - absX * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1) * absX, (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1) * absY, pixelSize - absX * (borderOffset * 2 + 1), pixelSize - absY * (borderOffset * 2 + 1), color);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1) * absY, (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1) * absX, pixelSize - absY * (borderOffset * 2 + 1), pixelSize - absX * (borderOffset * 2 + 1), color);
    PixelDrawTriangle(pixel.key, rotatedPos, WHITE);
}

void PixelDrawWireIntersection(Pixel pixel)
{
    Position rotatedPos = RotateDirection(right, pixel.dir);
    Position rotatedPosS = RotateDirection(down, pixel.dir);

    Color colorFront = {pixel.red, pixel.green, pixel.blue, 255};
    Color colorBack = {pixel.extraRed, pixel.extraGreen, pixel.extraBlue, 255};

    int absX = abs(rotatedPos.x);
    int absY = abs(rotatedPos.y);
    int borderOffset = (int)floorf(pixelSize / 6.0f);

    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset * absX, (pixel.key.y - screenPosY) * pixelSize + borderOffset * absY, pixelSize - absX * (borderOffset * 2 - 1), pixelSize - absY * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1) * absX, (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1) * absY, pixelSize - absX * (borderOffset * 2 + 1), pixelSize - absY * (borderOffset * 2 + 1), colorBack);
    PixelDrawTriangle(pixel.key, rotatedPosS, WHITE);

    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset * absY, (pixel.key.y - screenPosY) * pixelSize + borderOffset * absX, pixelSize - absY * (borderOffset * 2 - 1), pixelSize - absX * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1) * absY, (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1) * absX, pixelSize - absY * (borderOffset * 2 + 1), pixelSize - absX * (borderOffset * 2 + 1), colorFront);
    PixelDrawTriangle(pixel.key, rotatedPos, WHITE);
}

void PixelDrawWireForwardSender(Pixel pixel)
{
    Color color = {pixel.red, pixel.green, pixel.blue, 255};
    Position rotatedPos = RotateDirection(right, pixel.dir);

    int absX = abs(rotatedPos.x);
    int absY = abs(rotatedPos.y);
    int borderOffset = (int)floorf(pixelSize / 6.0f);

    DrawRectangle((pixel.key.x - screenPosX - copysignf(0.25f, rotatedPos.x) + 0.25f) * pixelSize + borderOffset * absY, (pixel.key.y - screenPosY - copysignf(0.25f, rotatedPos.y) + 0.25f) * pixelSize + borderOffset * absX, pixelSize * (1 - absX / 2.0f) - absY * (borderOffset * 2 - 1), pixelSize * (1 - absY / 2.0f) - absX * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset, (pixel.key.y - screenPosY) * pixelSize + borderOffset, pixelSize - (borderOffset * 2 - 1), pixelSize - (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX - copysignf(0.25f, rotatedPos.x) + 0.25f) * pixelSize + (borderOffset + 1) * absY, (pixel.key.y - screenPosY - copysignf(0.25f, rotatedPos.y) + 0.25f) * pixelSize + (borderOffset + 1) * absX, pixelSize * (1 - absX / 2.0f) - absY * (borderOffset * 2 + 1), pixelSize * (1 - absY / 2.0f) - absX * (borderOffset * 2 + 1), color);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1), (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1), pixelSize - (borderOffset * 2 + 1), pixelSize - (borderOffset * 2 + 1), color);
}

void PixelDrawWireForward(Pixel pixel)
{
    Color color = {pixel.red, pixel.green, pixel.blue, 255};
    int borderOffset = (int)floorf(pixelSize / 6.0f);

    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset, (pixel.key.y - screenPosY) * pixelSize + borderOffset, pixelSize - (borderOffset * 2 - 1), pixelSize - (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1), (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1), pixelSize - (borderOffset * 2 + 1), pixelSize - (borderOffset * 2 + 1), color);
}

void PixelDrawWireForwardReciever(Pixel pixel)
{
    Color color = {pixel.red, pixel.green, pixel.blue, 255};
    Position rotatedPos = RotateDirection(right, pixel.dir);

    int absX = abs(rotatedPos.x);
    int absY = abs(rotatedPos.y);
    int borderOffset = (int)floorf(pixelSize / 6.0f);

    DrawRectangle((pixel.key.x - screenPosX - copysignf(0.25f, -rotatedPos.x) + 0.25f) * pixelSize + borderOffset * absY, (pixel.key.y - screenPosY - copysignf(0.25f, -rotatedPos.y) + 0.25f) * pixelSize + borderOffset * absX, pixelSize * (1 - absX / 2.0f) - absY * (borderOffset * 2 - 1), pixelSize * (1 - absY / 2.0f) - absX * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX - copysignf(0.25f, -rotatedPos.x) + 0.25f) * pixelSize + (borderOffset + 1) * absY, (pixel.key.y - screenPosY - copysignf(0.25f, -rotatedPos.y) + 0.25f) * pixelSize + (borderOffset + 1) * absX, pixelSize * (1 - absX / 2.0f) - absY * (borderOffset * 2 + 1), pixelSize * (1 - absY / 2.0f) - absX * (borderOffset * 2 + 1), color);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset, (pixel.key.y - screenPosY) * pixelSize + borderOffset, pixelSize - (borderOffset * 2 - 1), pixelSize - (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1), (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1), pixelSize - (borderOffset * 2 + 1), pixelSize - (borderOffset * 2 + 1), color);
    PixelDrawTriangle(pixel.key, rotatedPos, WHITE);
}

void PixelDrawWireBackwardSender(Pixel pixel)
{
    Color color = {pixel.red, pixel.green, pixel.blue, 255};
    Position rotatedPos = RotateDirection(right, pixel.dir);

    int absX = abs(rotatedPos.x);
    int absY = abs(rotatedPos.y);
    int borderOffset = (int)floorf(pixelSize / 6.0f);

    DrawRectangle((pixel.key.x - screenPosX - copysignf(0.25f, rotatedPos.x) + 0.25f) * pixelSize + borderOffset * absY, (pixel.key.y - screenPosY - copysignf(0.25f, rotatedPos.y) + 0.25f) * pixelSize + borderOffset * absX, pixelSize * (1 - absX / 2.0f) - absY * (borderOffset * 2 - 1), pixelSize * (1 - absY / 2.0f) - absX * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX - copysignf(0.25f, rotatedPos.x) + 0.25f) * pixelSize + (borderOffset + 1) * absY, (pixel.key.y - screenPosY - copysignf(0.25f, rotatedPos.y) + 0.25f) * pixelSize + (borderOffset + 1) * absX, pixelSize * (1 - absX / 2.0f) - absY * (borderOffset * 2 + 1), pixelSize * (1 - absY / 2.0f) - absX * (borderOffset * 2 + 1), color);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset, (pixel.key.y - screenPosY) * pixelSize + borderOffset, pixelSize - (borderOffset * 2 - 1), pixelSize - (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1), (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1), pixelSize - (borderOffset * 2 + 1), pixelSize - (borderOffset * 2 + 1), color);
    DrawRectangle((pixel.key.x - screenPosX + 0.375f) * pixelSize + 1, (pixel.key.y - screenPosY + 0.375f) * pixelSize + 1, pixelSize / 4.0f, pixelSize / 4.0f, WHITE);
}

void PixelDrawWireBackward(Pixel pixel)
{
    Color color = {pixel.red, pixel.green, pixel.blue, 255};
    int borderOffset = (int)floorf(pixelSize / 6.0f);

    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset, (pixel.key.y - screenPosY) * pixelSize + borderOffset, pixelSize - (borderOffset * 2 - 1), pixelSize - (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1), (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1), pixelSize - (borderOffset * 2 + 1), pixelSize - (borderOffset * 2 + 1), color);
    DrawRectangle((pixel.key.x - screenPosX + 0.375f) * pixelSize + 1, (pixel.key.y - screenPosY + 0.375f) * pixelSize + 1, pixelSize / 4.0f, pixelSize / 4.0f, WHITE);
}

void PixelDrawWireBackwardReciever(Pixel pixel)
{
    Color color = {pixel.red, pixel.green, pixel.blue, 255};
    Position rotatedPos = RotateDirection(right, pixel.dir);

    int absX = abs(rotatedPos.x);
    int absY = abs(rotatedPos.y);
    int borderOffset = (int)floorf(pixelSize / 6.0f);

    DrawRectangle((pixel.key.x - screenPosX - copysignf(0.25f, -rotatedPos.x) + 0.25f) * pixelSize + borderOffset * absY, (pixel.key.y - screenPosY - copysignf(0.25f, -rotatedPos.y) + 0.25f) * pixelSize + borderOffset * absX, pixelSize * (1 - absX / 2.0f) - absY * (borderOffset * 2 - 1), pixelSize * (1 - absY / 2.0f) - absX * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset, (pixel.key.y - screenPosY) * pixelSize + borderOffset, pixelSize - (borderOffset * 2 - 1), pixelSize - (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX - copysignf(0.25f, -rotatedPos.x) + 0.25f) * pixelSize + (borderOffset + 1) * absY, (pixel.key.y - screenPosY - copysignf(0.25f, -rotatedPos.y) + 0.25f) * pixelSize + (borderOffset + 1) * absX, pixelSize * (1 - absX / 2.0f) - absY * (borderOffset * 2 + 1), pixelSize * (1 - absY / 2.0f) - absX * (borderOffset * 2 + 1), color);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1), (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1), pixelSize - (borderOffset * 2 + 1), pixelSize - (borderOffset * 2 + 1), color);
    PixelDrawTriangle(pixel.key, rotatedPos, WHITE);
}

void PixelDrawWireGate(Pixel pixel)
{
    Color color = {pixel.red, pixel.green, pixel.blue, 255};
    bool closed = false;
    if (pixel.extraRed + pixel.extraGreen + pixel.extraBlue != 0)
        closed = true;

    Position rotatedPos = RotateDirection(right, pixel.dir);

    int absX = abs(rotatedPos.x);
    int absY = abs(rotatedPos.y);
    int borderOffset = (int)floorf(pixelSize / 6.0f);

    if (!closed)
        DrawRectangle((pixel.key.x - screenPosX) * pixelSize + absX * (pixelSize - borderOffset) / 2.0f, (pixel.key.y - screenPosY) * pixelSize + absY * (pixelSize - borderOffset) / 2.0f, pixelSize * absY + absX * (borderOffset + 1), pixelSize * absX + absY * (borderOffset + 1), WHITE);

    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset * absY, (pixel.key.y - screenPosY) * pixelSize + borderOffset * absX, pixelSize - absY * (borderOffset * 2 - 1), pixelSize - absX * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1) * absY, (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1) * absX, pixelSize - absY * (borderOffset * 2 + 1), pixelSize - absX * (borderOffset * 2 + 1), color);
    PixelDrawTriangle(pixel.key, rotatedPos, WHITE);

    if (closed)
        DrawRectangle((pixel.key.x - screenPosX) * pixelSize + absX * (pixelSize - borderOffset) / 2.0f, (pixel.key.y - screenPosY) * pixelSize + absY * (pixelSize - borderOffset) / 2.0f, pixelSize * absY + absX * (borderOffset + 1), pixelSize * absX + absY * (borderOffset + 1), WHITE);
}

void PixelDrawWireInverseGate(Pixel pixel)
{
    Color color = {pixel.red, pixel.green, pixel.blue, 255};
    bool closed = false;
    if (pixel.extraRed + pixel.extraGreen + pixel.extraBlue == 0)
        closed = true;

    Position rotatedPos = RotateDirection(right, pixel.dir);

    int absX = abs(rotatedPos.x);
    int absY = abs(rotatedPos.y);
    int borderOffset = (int)floorf(pixelSize / 6.0f);

    if (!closed)
    {
        DrawRectangle((pixel.key.x - screenPosX) * pixelSize + absX * (pixelSize - borderOffset * 2) / 2.0f, (pixel.key.y - screenPosY) * pixelSize + absY * (pixelSize - borderOffset * 2) / 2.0f, pixelSize * absY + absX * (borderOffset * 2 + 1), pixelSize * absX + absY * (borderOffset * 2 + 1), WHITE);
        DrawRectangle((pixel.key.x - screenPosX) * pixelSize + absX * (pixelSize - borderOffset) / 2.0f, (pixel.key.y - screenPosY) * pixelSize + absY * (pixelSize - borderOffset) / 2.0f, pixelSize * absY + absX * (borderOffset + 1), pixelSize * absX + absY * (borderOffset + 1), BLACK);
    }

    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset * absY, (pixel.key.y - screenPosY) * pixelSize + borderOffset * absX, pixelSize - absY * (borderOffset * 2 - 1), pixelSize - absX * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1) * absY, (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1) * absX, pixelSize - absY * (borderOffset * 2 + 1), pixelSize - absX * (borderOffset * 2 + 1), color);
    PixelDrawTriangle(pixel.key, rotatedPos, WHITE);

    if (closed)
    {
        DrawRectangle((pixel.key.x - screenPosX) * pixelSize + absX * (pixelSize - borderOffset * 2) / 2.0f, (pixel.key.y - screenPosY) * pixelSize + absY * (pixelSize - borderOffset * 2) / 2.0f, pixelSize * absY + absX * (borderOffset * 2 + 1), pixelSize * absX + absY * (borderOffset * 2 + 1), WHITE);
        DrawRectangle((pixel.key.x - screenPosX) * pixelSize + absX * (pixelSize - borderOffset) / 2.0f, (pixel.key.y - screenPosY) * pixelSize + absY * (pixelSize - borderOffset) / 2.0f, pixelSize * absY + absX * (borderOffset + 1), pixelSize * absX + absY * (borderOffset + 1), BLACK);
    }
}

void PixelDrawWireExclusiveGate(Pixel pixel)
{
    Color color = {pixel.red, pixel.green, pixel.blue, 255};
    bool closed = false;

    if (pixel.extraRed + pixel.extraGreen + pixel.extraBlue == 0)
        closed = true;

    Position rotatedPos = RotateDirection(right, pixel.dir);

    int absX = abs(rotatedPos.x);
    int absY = abs(rotatedPos.y);
    int borderOffset = (int)floorf(pixelSize / 6.0f);

    Rectangle newRect;
    newRect.width = pixelSize + 2;
    newRect.height = borderOffset + 1;
    newRect.x = (pixel.key.x - screenPosX + 0.5f) * pixelSize;
    newRect.y = (pixel.key.y - screenPosY + 0.5f) * pixelSize;

    Vector2 rectOrigin;
    rectOrigin.x = newRect.width / 2.0f;
    rectOrigin.y = newRect.height / 2.0f;

    if (!closed)
    {
        DrawRectanglePro(newRect, rectOrigin, 45, WHITE);
        DrawRectanglePro(newRect, rectOrigin, -45, WHITE);
    }

    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset * absY, (pixel.key.y - screenPosY) * pixelSize + borderOffset * absX, pixelSize - absY * (borderOffset * 2 - 1), pixelSize - absX * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1) * absY, (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1) * absX, pixelSize - absY * (borderOffset * 2 + 1), pixelSize - absX * (borderOffset * 2 + 1), color);
    PixelDrawTriangle(pixel.key, rotatedPos, WHITE);

    if (closed)
    {
        DrawRectanglePro(newRect, rectOrigin, 45, WHITE);
        DrawRectanglePro(newRect, rectOrigin, -45, WHITE);
    }
}

void PixelDrawWireSubtractor(Pixel pixel)
{
    Color color = {pixel.red, pixel.green, pixel.blue, 255};
    Position rotatedPos = RotateDirection(right, pixel.dir);

    int absX = abs(rotatedPos.x);
    int absY = abs(rotatedPos.y);
    int borderOffset = (int)floorf(pixelSize / 6.0f);

    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset * absX, (pixel.key.y - screenPosY) * pixelSize + borderOffset * absY, pixelSize - absX * (borderOffset * 2 - 1), pixelSize - absY * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1) * absX, (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1) * absY, pixelSize - absX * (borderOffset * 2 + 1), pixelSize - absY * (borderOffset * 2 + 1), color);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset * absY, (pixel.key.y - screenPosY) * pixelSize + borderOffset * absX, pixelSize - absY * (borderOffset * 2 - 1), pixelSize - absX * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1) * absY, (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1) * absX, pixelSize - absY * (borderOffset * 2 + 1), pixelSize - absX * (borderOffset * 2 + 1), color);
    PixelDrawTriangle(pixel.key, rotatedPos, WHITE);
}

void PixelDrawWireInverter(Pixel pixel)
{
    Color color = {pixel.red, pixel.green, pixel.blue, 255};
    Position rotatedPos = RotateDirection(right, pixel.dir);

    int absX = abs(rotatedPos.x);
    int absY = abs(rotatedPos.y);
    int borderOffset = (int)floorf(pixelSize / 6.0f);

    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset * absY, (pixel.key.y - screenPosY) * pixelSize + borderOffset * absX, pixelSize - absY * (borderOffset * 2 - 1), pixelSize - absX * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1) * absY, (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1) * absX, pixelSize - absY * (borderOffset * 2 + 1), pixelSize - absX * (borderOffset * 2 + 1), color);
    DrawRectangle((pixel.key.x - screenPosX + (-rotatedPos.x + 1) / 6.0f * absX) * pixelSize + absY * (pixelSize - borderOffset) / 2.0f, (pixel.key.y - screenPosY + (-rotatedPos.y + 1) / 6.0f * absY) * pixelSize + absX * (pixelSize - borderOffset) / 2.0f, (1 - absX / 3.0f) * pixelSize * absX + absY * (borderOffset + 1), (1 - absY / 3.0f) * pixelSize * absY + absX * (borderOffset + 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX + ((rotatedPos.x + 1) / 2.0f) * absX) * pixelSize + absY * (pixelSize - borderOffset) / 2.0f + borderOffset * (copysignf(0.5f, -rotatedPos.x) - 0.5f), (pixel.key.y - screenPosY + ((rotatedPos.y + 1) / 2.0) * absY) * pixelSize + absX * (pixelSize - borderOffset) / 2.0f + borderOffset * (copysignf(0.5f, -rotatedPos.y) - 0.5f), borderOffset, borderOffset, WHITE);
}

void PixelDrawWireEquals(Pixel pixel)
{
    Color color = {pixel.red, pixel.green, pixel.blue, 255};
    Position rotatedPos = RotateDirection(right, pixel.dir);

    int absX = abs(rotatedPos.x);
    int absY = abs(rotatedPos.y);
    int borderOffset = (int)floorf(pixelSize / 6.0f);

    DrawRectangle((pixel.key.x - screenPosX + copysignf(0.25f, rotatedPos.x) - 0.25f + absX / 2.0f) * pixelSize + borderOffset * absY, (pixel.key.y - screenPosY + copysignf(0.25f, rotatedPos.y) - 0.25f + absY / 2.0f) * pixelSize + borderOffset * absX, pixelSize * (1 - absX / 2.0f) - absY * (borderOffset * 2 - 1), pixelSize * (1 - absY / 2.0f) - absX * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset * absX, (pixel.key.y - screenPosY) * pixelSize + borderOffset * absY, pixelSize - absX * (borderOffset * 2 - 1), pixelSize - absY * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX + copysignf(0.25f, rotatedPos.x) - 0.25f + absX / 2.0f) * pixelSize + (borderOffset + 1) * absY, (pixel.key.y - screenPosY + copysignf(0.25f, rotatedPos.y) - 0.25f + absY / 2.0f) * pixelSize + (borderOffset + 1) * absX, pixelSize * (1 - absX / 2.0f) - absY * (borderOffset * 2 + 1), pixelSize * (1 - absY / 2.0f) - absX * (borderOffset * 2 + 1), color);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1) * absX, (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1) * absY, pixelSize - absX * (borderOffset * 2 + 1), pixelSize - absY * (borderOffset * 2 + 1), color);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + absX * (pixelSize - borderOffset * 2) / 2.0f, (pixel.key.y - screenPosY) * pixelSize + absY * (pixelSize + borderOffset * 2) / 2.0f, pixelSize * absY + absX * borderOffset, pixelSize * absX + absY * borderOffset, WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + absX * (pixelSize + borderOffset * 2) / 2.0f, (pixel.key.y - screenPosY) * pixelSize + absY * (pixelSize - borderOffset * 2) / 2.0f, pixelSize * absY + absX * borderOffset, pixelSize * absX + absY * borderOffset, WHITE);
}

void PixelDrawStorage(Pixel pixel)
{
    Color color = {pixel.red, pixel.green, pixel.blue, 255};
    Position rotatedPos = RotateDirection(right, pixel.dir);

    int absX = abs(rotatedPos.x);
    int absY = abs(rotatedPos.y);
    int borderOffset = (int)floorf(pixelSize / 6.0f);

    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset * absY, (pixel.key.y - screenPosY) * pixelSize + borderOffset * absX, pixelSize - absY * (borderOffset * 2 - 1), pixelSize - absX * (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1) * absY, (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1) * absX, pixelSize - absY * (borderOffset * 2 + 1), pixelSize - absX * (borderOffset * 2 + 1), color);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + borderOffset, (pixel.key.y - screenPosY) * pixelSize + borderOffset, pixelSize - (borderOffset * 2 - 1), pixelSize - (borderOffset * 2 - 1), WHITE);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset + 1), (pixel.key.y - screenPosY) * pixelSize + (borderOffset + 1), pixelSize - (borderOffset * 2 + 1), pixelSize - (borderOffset * 2 + 1), BLACK);
    DrawRectangle((pixel.key.x - screenPosX) * pixelSize + (borderOffset * 2 + 1), (pixel.key.y - screenPosY) * pixelSize + (borderOffset * 2 + 1), pixelSize - (borderOffset * 4 + 1), pixelSize - (borderOffset * 4 + 1), color);
    PixelDrawTriangle(pixel.key, rotatedPos, WHITE);
}

//--------Behaviours--------//
void PixelBehaviourGenerator(Generator gen, Color color)
{
    PixelBehaviour behaviour = behaviours[gen.type];
    Pixel *pixel = GetPixel(gen.key);
    for (int out = 0; out < behaviour.outputCount; out++)
    {
        Position output = RotateDirection(behaviour.output[out], pixel->dir);
        Position pos = {gen.key.x + output.x, gen.key.y + output.y, gen.key.z + output.z};
        Pixel *otherPixel = GetPixel(pos);
        if (otherPixel == NULL)
            continue;
        PixelBehaviour otherBehaviour = behaviours[otherPixel->type];
        if (otherBehaviour.inputCount <= 0)
            continue;
        for (int inp = 0; inp < otherBehaviour.inputCount; inp++)
        {
            Position input = RotateDirection(otherBehaviour.input[inp], otherPixel->dir);
            if (output.x == -input.x && output.y == -input.y && output.z == -input.z)
            {
                int inpDir = PosToDir(otherBehaviour.input[inp]);
                otherPixel->inpColor[inpDir] = color;

                if (otherBehaviour.isMod)
                    AddMod(otherPixel->key, gen.key);
                else
                    ExecutePixelBehaviour(otherPixel, gen.key);
                break;
            }
        }
    }
}

void PixelBehaviourBulb(Pixel *pixel, Position genPos)
{
    pixel->red = 0;
    pixel->green = 0;
    pixel->blue = 0;
    for (int i = 0; i < 6; i++)
    {
        pixel->red = min(255, pixel->red + pixel->inpColor[i].r);
        pixel->green = min(255, pixel->green + pixel->inpColor[i].g);
        pixel->blue = min(255, pixel->blue + pixel->inpColor[i].b);
    }
}

void PixelBehaviourWire(Pixel *pixel, Position genPos)
{
    PixelBehaviour behaviour = behaviours[pixel->type];
    pixel->red = 0;
    pixel->green = 0;
    pixel->blue = 0;
    for (int i = 0; i < 6; i++)
    {
        pixel->red = min(255, pixel->red + pixel->inpColor[i].r);
        pixel->green = min(255, pixel->green + pixel->inpColor[i].g);
        pixel->blue = min(255, pixel->blue + pixel->inpColor[i].b);
    }

    for (int out = 0; out < behaviour.outputCount; out++)
    {
        Position output = RotateDirection(behaviour.output[out], pixel->dir);
        Position pos = {pixel->key.x + output.x, pixel->key.y + output.y, pixel->key.z + output.z};
        Pixel *otherPixel = GetPixel(pos);

        if (otherPixel == NULL)
            continue;

        PixelBehaviour otherBehaviour = behaviours[otherPixel->type];
        if (otherBehaviour.inputCount <= 0)
            continue;
        for (int inp = 0; inp < otherBehaviour.inputCount; inp++)
        {
            Position input = RotateDirection(otherBehaviour.input[inp], otherPixel->dir);
            if (output.x == -input.x && output.y == -input.y && output.z == -input.z)
            {
                int inpDir = PosToDir(otherBehaviour.input[inp]);
                Color inpColor = {pixel->red, pixel->green, pixel->blue, 255};
                otherPixel->inpColor[inpDir] = inpColor;

                if (otherBehaviour.isMod)
                    AddMod(otherPixel->key, genPos);
                else
                    ExecutePixelBehaviour(otherPixel, genPos);
            }
        }
    }
}

void PixelBehaviourSplitter(Pixel *pixel, Position genPos)
{
    PixelBehaviour behaviour = behaviours[pixel->type];
    pixel->red = 0;
    pixel->green = 0;
    pixel->blue = 0;
    for (int i = 0; i < 6; i++)
    {
        pixel->red = min(255, pixel->red + pixel->inpColor[i].r);
        pixel->green = min(255, pixel->green + pixel->inpColor[i].g);
        pixel->blue = min(255, pixel->blue + pixel->inpColor[i].b);
    }
    pixel->red /= behaviour.outputCount;
    pixel->green /= behaviour.outputCount;
    pixel->blue /= behaviour.outputCount;

    for (int out = 0; out < behaviour.outputCount; out++)
    {
        Position output = RotateDirection(behaviour.output[out], pixel->dir);
        Position pos = {pixel->key.x + output.x, pixel->key.y + output.y, pixel->key.z + output.z};
        Pixel *otherPixel = GetPixel(pos);

        if (otherPixel == NULL)
            continue;

        PixelBehaviour otherBehaviour = behaviours[otherPixel->type];
        if (otherBehaviour.inputCount <= 0)
            continue;
        for (int inp = 0; inp < otherBehaviour.inputCount; inp++)
        {
            Position input = RotateDirection(otherBehaviour.input[inp], otherPixel->dir);
            if (output.x == -input.x && output.y == -input.y && output.z == -input.z)
            {
                int inpDir = PosToDir(otherBehaviour.input[inp]);
                Color inpColor = {pixel->red, pixel->green, pixel->blue, 255};
                otherPixel->inpColor[inpDir] = inpColor;

                if (otherBehaviour.isMod)
                    AddMod(otherPixel->key, genPos);
                else
                    ExecutePixelBehaviour(otherPixel, genPos);
                break;
            }
        }
    }
}

void PixelBehaviourRGBSplitter(Pixel *pixel, Position genPos)
{
    PixelBehaviour behaviour = behaviours[pixel->type];
    pixel->red = 0;
    pixel->green = 0;
    pixel->blue = 0;
    for (int i = 0; i < 6; i++)
    {
        pixel->red = min(255, pixel->red + pixel->inpColor[i].r);
        pixel->green = min(255, pixel->green + pixel->inpColor[i].g);
        pixel->blue = min(255, pixel->blue + pixel->inpColor[i].b);
    }

    for (int out = 0; out < behaviour.outputCount; out++)
    {
        Position output = RotateDirection(behaviour.output[out], pixel->dir);
        Position pos = {pixel->key.x + output.x, pixel->key.y + output.y, pixel->key.z + output.z};
        Pixel *otherPixel = GetPixel(pos);

        if (otherPixel == NULL)
            continue;

        PixelBehaviour otherBehaviour = behaviours[otherPixel->type];
        if (otherBehaviour.inputCount <= 0)
            continue;
        for (int inp = 0; inp < otherBehaviour.inputCount; inp++)
        {
            Position input = RotateDirection(otherBehaviour.input[inp], otherPixel->dir);
            if (output.x == -input.x && output.y == -input.y && output.z == -input.z)
            {
                int inpDir = PosToDir(otherBehaviour.input[inp]);
                Color inpColor;
                inpColor.r = out == 1 ? pixel->inpColor[1].r : 0;
                inpColor.g = out == 2 ? pixel->inpColor[1].g : 0;
                inpColor.b = out == 0 ? pixel->inpColor[1].b : 0;
                inpColor.a = 255;
                otherPixel->inpColor[inpDir] = inpColor;

                if (otherBehaviour.isMod)
                    AddMod(otherPixel->key, genPos);
                else
                    ExecutePixelBehaviour(otherPixel, genPos);
                break;
            }
        }
    }
}

void PixelBehaviourIntersection(Pixel *pixel, Position genPos)
{
    PixelBehaviour behaviour = behaviours[pixel->type];
    pixel->red = pixel->inpColor[1].r;
    pixel->green = pixel->inpColor[1].g;
    pixel->blue = pixel->inpColor[1].b;
    pixel->extraRed = pixel->inpColor[3].r;
    pixel->extraGreen = pixel->inpColor[3].g;
    pixel->extraBlue = pixel->inpColor[3].b;

    for (int out = 0; out < behaviour.outputCount; out++)
    {
        Position output = RotateDirection(behaviour.output[out], pixel->dir);
        Position pos = {pixel->key.x + output.x, pixel->key.y + output.y, pixel->key.z + output.z};
        Pixel *otherPixel = GetPixel(pos);

        if (otherPixel == NULL)
            continue;
        if (out == 0 && pixel->red + pixel->green + pixel->blue == 0)
            continue;
        if (out == 1 && pixel->extraRed + pixel->extraGreen + pixel->extraBlue == 0)
            continue;

        PixelBehaviour otherBehaviour = behaviours[otherPixel->type];
        if (otherBehaviour.inputCount <= 0)
            continue;
        for (int inp = 0; inp < otherBehaviour.inputCount; inp++)
        {
            Position input = RotateDirection(otherBehaviour.input[inp], otherPixel->dir);
            if (output.x == -input.x && output.y == -input.y && output.z == -input.z)
            {
                int inpDir = PosToDir(otherBehaviour.input[inp]);
                Color inpColor;
                inpColor.r = pixel->inpColor[1 + PosToDir(behaviour.output[out])].r;
                inpColor.g = pixel->inpColor[1 + PosToDir(behaviour.output[out])].g;
                inpColor.b = pixel->inpColor[1 + PosToDir(behaviour.output[out])].b;
                inpColor.a = 255;
                otherPixel->inpColor[inpDir] = inpColor;

                if (otherBehaviour.isMod)
                    AddMod(otherPixel->key, genPos);
                else
                    ExecutePixelBehaviour(otherPixel, genPos);
                break;
            }
        }
    }
}

void PixelBehaviourGate(Pixel *pixel, Position genPos)
{
    PixelBehaviour behaviour = behaviours[pixel->type];
    pixel->red = pixel->inpColor[1].r;
    pixel->green = pixel->inpColor[1].g;
    pixel->blue = pixel->inpColor[1].b;
    pixel->extraRed = min(255, pixel->inpColor[2].r + pixel->inpColor[3].r);
    pixel->extraGreen = min(255, pixel->inpColor[2].g + pixel->inpColor[3].g);
    pixel->extraBlue = min(255, pixel->inpColor[2].b + pixel->inpColor[3].b);

    if (pixel->extraRed + pixel->extraGreen + pixel->extraBlue != 0)
        return;

    for (int out = 0; out < behaviour.outputCount; out++)
    {
        Position output = RotateDirection(behaviour.output[out], pixel->dir);
        Position pos = {pixel->key.x + output.x, pixel->key.y + output.y, pixel->key.z + output.z};
        Pixel *otherPixel = GetPixel(pos);

        if (otherPixel == NULL)
            continue;

        PixelBehaviour otherBehaviour = behaviours[otherPixel->type];
        if (otherBehaviour.inputCount <= 0)
            continue;
        for (int inp = 0; inp < otherBehaviour.inputCount; inp++)
        {
            Position input = RotateDirection(otherBehaviour.input[inp], otherPixel->dir);
            if (output.x == -input.x && output.y == -input.y && output.z == -input.z)
            {
                int inpDir = PosToDir(otherBehaviour.input[inp]);
                Color inpColor = {pixel->red, pixel->green, pixel->blue, 255};
                otherPixel->inpColor[inpDir] = inpColor;

                if (otherBehaviour.isMod)
                    AddMod(otherPixel->key, genPos);
                else
                    ExecutePixelBehaviour(otherPixel, genPos);
                break;
            }
        }
    }
}

void PixelBehaviourInverseGate(Pixel *pixel, Position genPos)
{
    PixelBehaviour behaviour = behaviours[pixel->type];
    pixel->red = pixel->inpColor[1].r;
    pixel->green = pixel->inpColor[1].g;
    pixel->blue = pixel->inpColor[1].b;
    pixel->extraRed = min(255, pixel->inpColor[2].r + pixel->inpColor[3].r);
    pixel->extraGreen = min(255, pixel->inpColor[2].g + pixel->inpColor[3].g);
    pixel->extraBlue = min(255, pixel->inpColor[2].b + pixel->inpColor[3].b);

    if (pixel->extraRed + pixel->extraGreen + pixel->extraBlue == 0)
        return;

    for (int out = 0; out < behaviour.outputCount; out++)
    {
        Position output = RotateDirection(behaviour.output[out], pixel->dir);
        Position pos = {pixel->key.x + output.x, pixel->key.y + output.y, pixel->key.z + output.z};
        Pixel *otherPixel = GetPixel(pos);

        if (otherPixel == NULL)
            continue;

        PixelBehaviour otherBehaviour = behaviours[otherPixel->type];
        if (otherBehaviour.inputCount <= 0)
            continue;
        for (int inp = 0; inp < otherBehaviour.inputCount; inp++)
        {
            Position input = RotateDirection(otherBehaviour.input[inp], otherPixel->dir);
            if (output.x == -input.x && output.y == -input.y && output.z == -input.z)
            {
                int inpDir = PosToDir(otherBehaviour.input[inp]);
                Color inpColor = {pixel->red, pixel->green, pixel->blue, 255};
                otherPixel->inpColor[inpDir] = inpColor;

                if (otherBehaviour.isMod)
                    AddMod(otherPixel->key, genPos);
                else
                    ExecutePixelBehaviour(otherPixel, genPos);
                break;
            }
        }
    }
}

void PixelBehaviourExclusiveGate(Pixel *pixel, Position genPos)
{
    PixelBehaviour behaviour = behaviours[pixel->type];
    pixel->red = pixel->inpColor[1].r;
    pixel->green = pixel->inpColor[1].g;
    pixel->blue = pixel->inpColor[1].b;

    pixel->extraRed = 255;
    pixel->extraGreen = 255;
    pixel->extraBlue = 255;

    int color2 = pixel->inpColor[2].r + pixel->inpColor[2].g + pixel->inpColor[2].b;
    int color3 = pixel->inpColor[3].r + pixel->inpColor[3].g + pixel->inpColor[3].b;
    if ((color2 != 0 && color3 != 0) || (color2 == 0 && color3 == 0))
    {
        pixel->extraRed = 0;
        pixel->extraGreen = 0;
        pixel->extraBlue = 0;
        return;
    }

    for (int out = 0; out < behaviour.outputCount; out++)
    {
        Position output = RotateDirection(behaviour.output[out], pixel->dir);
        Position pos = {pixel->key.x + output.x, pixel->key.y + output.y, pixel->key.z + output.z};
        Pixel *otherPixel = GetPixel(pos);

        if (otherPixel == NULL)
            continue;

        PixelBehaviour otherBehaviour = behaviours[otherPixel->type];
        if (otherBehaviour.inputCount <= 0)
            continue;
        for (int inp = 0; inp < otherBehaviour.inputCount; inp++)
        {
            Position input = RotateDirection(otherBehaviour.input[inp], otherPixel->dir);
            if (output.x == -input.x && output.y == -input.y && output.z == -input.z)
            {
                int inpDir = PosToDir(otherBehaviour.input[inp]);
                Color inpColor = {pixel->red, pixel->green, pixel->blue, 255};
                otherPixel->inpColor[inpDir] = inpColor;

                if (otherBehaviour.isMod)
                    AddMod(otherPixel->key, genPos);
                else
                    ExecutePixelBehaviour(otherPixel, genPos);
                break;
            }
        }
    }
}

void PixelBehaviourSubtractor(Pixel *pixel, Position genPos)
{
    PixelBehaviour behaviour = behaviours[pixel->type];
    pixel->extraRed = min(255, pixel->inpColor[2].r + pixel->inpColor[3].r);
    pixel->extraGreen = min(255, pixel->inpColor[2].g + pixel->inpColor[3].g);
    pixel->extraBlue = min(255, pixel->inpColor[2].b + pixel->inpColor[3].b);
    pixel->red = max(0, pixel->inpColor[1].r - pixel->extraRed);
    pixel->green = max(0, pixel->inpColor[1].g - pixel->extraGreen);
    pixel->blue = max(0, pixel->inpColor[1].b - pixel->extraBlue);

    for (int out = 0; out < behaviour.outputCount; out++)
    {
        Position output = RotateDirection(behaviour.output[out], pixel->dir);
        Position pos = {pixel->key.x + output.x, pixel->key.y + output.y, pixel->key.z + output.z};
        Pixel *otherPixel = GetPixel(pos);

        if (otherPixel == NULL)
            continue;

        PixelBehaviour otherBehaviour = behaviours[otherPixel->type];
        if (otherBehaviour.inputCount <= 0)
            continue;
        for (int inp = 0; inp < otherBehaviour.inputCount; inp++)
        {
            Position input = RotateDirection(otherBehaviour.input[inp], otherPixel->dir);
            if (output.x == -input.x && output.y == -input.y && output.z == -input.z)
            {
                int inpDir = PosToDir(otherBehaviour.input[inp]);
                Color inpColor = {pixel->red, pixel->green, pixel->blue, 255};
                otherPixel->inpColor[inpDir] = inpColor;

                if (otherBehaviour.isMod)
                    AddMod(otherPixel->key, genPos);
                else
                    ExecutePixelBehaviour(otherPixel, genPos);
                break;
            }
        }
    }
}

void PixelBehaviourInverter(Pixel *pixel, Position genPos)
{
    PixelBehaviour behaviour = behaviours[pixel->type];
    pixel->red = 0;
    pixel->green = 0;
    pixel->blue = 0;
    for (int i = 0; i < 6; i++)
    {
        pixel->red = min(255, pixel->red + pixel->inpColor[i].r);
        pixel->green = min(255, pixel->green + pixel->inpColor[i].g);
        pixel->blue = min(255, pixel->blue + pixel->inpColor[i].b);
    }
    pixel->red = 255 - pixel->red;
    pixel->green = 255 - pixel->green;
    pixel->blue = 255 - pixel->blue;

    pixel->extraRed = 255;
    pixel->extraGreen = 255;
    pixel->extraBlue = 255;

    for (int out = 0; out < behaviour.outputCount; out++)
    {
        Position output = RotateDirection(behaviour.output[out], pixel->dir);
        Position pos = {pixel->key.x + output.x, pixel->key.y + output.y, pixel->key.z + output.z};
        Pixel *otherPixel = GetPixel(pos);

        if (otherPixel == NULL)
            continue;

        PixelBehaviour otherBehaviour = behaviours[otherPixel->type];
        if (otherBehaviour.inputCount <= 0)
            continue;
        for (int inp = 0; inp < otherBehaviour.inputCount; inp++)
        {
            Position input = RotateDirection(otherBehaviour.input[inp], otherPixel->dir);
            if (output.x == -input.x && output.y == -input.y && output.z == -input.z)
            {
                int inpDir = PosToDir(otherBehaviour.input[inp]);
                Color inpColor = {pixel->red, pixel->green, pixel->blue, 255};
                otherPixel->inpColor[inpDir] = inpColor;

                if (otherBehaviour.isMod)
                    AddMod(otherPixel->key, genPos);
                else
                    ExecutePixelBehaviour(otherPixel, genPos);
                break;
            }
        }
    }
}

void PixelBehaviourEquals(Pixel *pixel, Position genPos)
{
    PixelBehaviour behaviour = behaviours[pixel->type];
    pixel->red = 0;
    pixel->green = 0;
    pixel->blue = 0;
    if (pixel->inpColor[2].r == pixel->inpColor[3].r && pixel->inpColor[2].g == pixel->inpColor[3].g && pixel->inpColor[2].b == pixel->inpColor[3].b)
    {
        pixel->red = pixel->inpColor[2].r;
        pixel->green = pixel->inpColor[2].g;
        pixel->blue = pixel->inpColor[2].b;
    }

    for (int out = 0; out < behaviour.outputCount; out++)
    {
        Position output = RotateDirection(behaviour.output[out], pixel->dir);
        Position pos = {pixel->key.x + output.x, pixel->key.y + output.y, pixel->key.z + output.z};
        Pixel *otherPixel = GetPixel(pos);

        if (otherPixel == NULL)
            continue;

        PixelBehaviour otherBehaviour = behaviours[otherPixel->type];
        if (otherBehaviour.inputCount <= 0)
            continue;
        for (int inp = 0; inp < otherBehaviour.inputCount; inp++)
        {
            Position input = RotateDirection(otherBehaviour.input[inp], otherPixel->dir);
            if (output.x == -input.x && output.y == -input.y && output.z == -input.z)
            {
                int inpDir = PosToDir(otherBehaviour.input[inp]);
                Color inpColor = {pixel->red, pixel->green, pixel->blue, 255};
                otherPixel->inpColor[inpDir] = inpColor;

                if (otherBehaviour.isMod)
                    AddMod(otherPixel->key, genPos);
                else
                    ExecutePixelBehaviour(otherPixel, genPos);
                break;
            }
        }
    }
}

//--------Init Behaviours--------//
void InitBehaviours()
{
    screenWidth = trueScreenWidth / pixelSize;
    screenHeight = (trueScreenHeight - canvasHeight) / pixelSize;
    tpf = fps / tps;
    bezierK = sqrt(2) - 1;

    for (int i = 0; i < PixelTypeCount; i++)
    {
        PixelBehaviour *selectorBehaviour = &behaviours[i];
        selectorBehaviour->selectorPositionX = 1 + i * 2;
        selectorBehaviour->selectorPositionY = 41;
        if (i > 38)
        {
            selectorBehaviour->selectorPositionX -= 78;
            selectorBehaviour->selectorPositionY += 2;
        }
    }

    PixelBehaviour *bulbBehaviour = &behaviours[Bulb];
    bulbBehaviour->input[0] = right;
    bulbBehaviour->input[1] = left;
    bulbBehaviour->input[2] = down;
    bulbBehaviour->input[3] = up;
    bulbBehaviour->input[4] = forwards;
    bulbBehaviour->input[5] = backwards;
    bulbBehaviour->inputCount = 6;
    bulbBehaviour->outputCount = 0;
    bulbBehaviour->isGen = false;
    bulbBehaviour->isMod = false;
    bulbBehaviour->draw = PixelDrawBulb;
    bulbBehaviour->behaviour = PixelBehaviourBulb;

    PixelBehaviour *GeneratorWhiteBehaviour = &behaviours[GeneratorWhite];
    GeneratorWhiteBehaviour->output[0] = right;
    GeneratorWhiteBehaviour->output[1] = left;
    GeneratorWhiteBehaviour->output[2] = down;
    GeneratorWhiteBehaviour->output[3] = up;
    GeneratorWhiteBehaviour->output[4] = forwards;
    GeneratorWhiteBehaviour->output[5] = backwards;
    GeneratorWhiteBehaviour->inputCount = 0;
    GeneratorWhiteBehaviour->outputCount = 6;
    GeneratorWhiteBehaviour->isGen = true;
    GeneratorWhiteBehaviour->isMod = false;
    GeneratorWhiteBehaviour->draw = PixelDrawGeneratorWhite;
    GeneratorWhiteBehaviour->behaviour = NULL;

    PixelBehaviour *GeneratorRedBehaviour = &behaviours[GeneratorRed];
    GeneratorRedBehaviour->output[0] = right;
    GeneratorRedBehaviour->output[1] = left;
    GeneratorRedBehaviour->output[2] = down;
    GeneratorRedBehaviour->output[3] = up;
    GeneratorRedBehaviour->output[4] = forwards;
    GeneratorRedBehaviour->output[5] = backwards;
    GeneratorRedBehaviour->inputCount = 0;
    GeneratorRedBehaviour->outputCount = 6;
    GeneratorRedBehaviour->isGen = true;
    GeneratorRedBehaviour->isMod = false;
    GeneratorRedBehaviour->draw = PixelDrawGeneratorRed;
    GeneratorRedBehaviour->behaviour = NULL;

    PixelBehaviour *GeneratorGreenBehaviour = &behaviours[GeneratorGreen];
    GeneratorGreenBehaviour->output[0] = right;
    GeneratorGreenBehaviour->output[1] = left;
    GeneratorGreenBehaviour->output[2] = down;
    GeneratorGreenBehaviour->output[3] = up;
    GeneratorGreenBehaviour->output[4] = forwards;
    GeneratorGreenBehaviour->output[5] = backwards;
    GeneratorGreenBehaviour->inputCount = 0;
    GeneratorGreenBehaviour->outputCount = 6;
    GeneratorGreenBehaviour->isGen = true;
    GeneratorGreenBehaviour->isMod = false;
    GeneratorGreenBehaviour->draw = PixelDrawGeneratorGreen;
    GeneratorGreenBehaviour->behaviour = NULL;

    PixelBehaviour *GeneratorBlueBehaviour = &behaviours[GeneratorBlue];
    GeneratorBlueBehaviour->output[0] = right;
    GeneratorBlueBehaviour->output[1] = left;
    GeneratorBlueBehaviour->output[2] = down;
    GeneratorBlueBehaviour->output[3] = up;
    GeneratorBlueBehaviour->output[4] = forwards;
    GeneratorBlueBehaviour->output[5] = backwards;
    GeneratorBlueBehaviour->inputCount = 0;
    GeneratorBlueBehaviour->outputCount = 6;
    GeneratorBlueBehaviour->isGen = true;
    GeneratorBlueBehaviour->isMod = false;
    GeneratorBlueBehaviour->draw = PixelDrawGeneratorBlue;
    GeneratorBlueBehaviour->behaviour = NULL;

    PixelBehaviour *wireBehaviour = &behaviours[Wire];
    wireBehaviour->input[0] = left;
    wireBehaviour->output[0] = right;
    wireBehaviour->inputCount = 1;
    wireBehaviour->outputCount = 1;
    wireBehaviour->isGen = false;
    wireBehaviour->isMod = false;
    wireBehaviour->draw = PixelDrawWire;
    wireBehaviour->behaviour = PixelBehaviourWire;

    PixelBehaviour *wireCurveRBehaviour = &behaviours[WireCurveR];
    wireCurveRBehaviour->input[0] = down;
    wireCurveRBehaviour->output[0] = right;
    wireCurveRBehaviour->inputCount = 1;
    wireCurveRBehaviour->outputCount = 1;
    wireCurveRBehaviour->isGen = false;
    wireCurveRBehaviour->isMod = false;
    wireCurveRBehaviour->draw = PixelDrawWireCurveR;
    wireCurveRBehaviour->behaviour = PixelBehaviourWire;

    PixelBehaviour *wireCurveLBehaviour = &behaviours[WireCurveL];
    wireCurveLBehaviour->input[0] = up;
    wireCurveLBehaviour->output[0] = right;
    wireCurveLBehaviour->inputCount = 1;
    wireCurveLBehaviour->outputCount = 1;
    wireCurveLBehaviour->isGen = false;
    wireCurveLBehaviour->isMod = false;
    wireCurveLBehaviour->draw = PixelDrawWireCurveL;
    wireCurveLBehaviour->behaviour = PixelBehaviourWire;

    PixelBehaviour *WireClonerBehaviour = &behaviours[WireCloner];
    WireClonerBehaviour->input[0] = left;
    WireClonerBehaviour->output[0] = down;
    WireClonerBehaviour->output[1] = up;
    WireClonerBehaviour->inputCount = 1;
    WireClonerBehaviour->outputCount = 2;
    WireClonerBehaviour->isGen = false;
    WireClonerBehaviour->isMod = true;
    WireClonerBehaviour->draw = PixelDrawWireCloner;
    WireClonerBehaviour->behaviour = PixelBehaviourWire;

    PixelBehaviour *WireClonerRBehaviour = &behaviours[WireClonerR];
    WireClonerRBehaviour->input[0] = left;
    WireClonerRBehaviour->output[0] = right;
    WireClonerRBehaviour->output[1] = down;
    WireClonerRBehaviour->inputCount = 1;
    WireClonerRBehaviour->outputCount = 2;
    WireClonerRBehaviour->isGen = false;
    WireClonerRBehaviour->isMod = true;
    WireClonerRBehaviour->draw = PixelDrawWireClonerR;
    WireClonerRBehaviour->behaviour = PixelBehaviourWire;

    PixelBehaviour *WireClonerLBehaviour = &behaviours[WireClonerL];
    WireClonerLBehaviour->input[0] = left;
    WireClonerLBehaviour->output[0] = right;
    WireClonerLBehaviour->output[1] = up;
    WireClonerLBehaviour->inputCount = 1;
    WireClonerLBehaviour->outputCount = 2;
    WireClonerLBehaviour->isGen = false;
    WireClonerLBehaviour->isMod = true;
    WireClonerLBehaviour->draw = PixelDrawWireClonerL;
    WireClonerLBehaviour->behaviour = PixelBehaviourWire;

    PixelBehaviour *WireClonerAllBehaviour = &behaviours[WireClonerAll];
    WireClonerAllBehaviour->input[0] = left;
    WireClonerAllBehaviour->output[0] = right;
    WireClonerAllBehaviour->output[1] = down;
    WireClonerAllBehaviour->output[2] = up;
    WireClonerAllBehaviour->inputCount = 1;
    WireClonerAllBehaviour->outputCount = 3;
    WireClonerAllBehaviour->isGen = false;
    WireClonerAllBehaviour->isMod = true;
    WireClonerAllBehaviour->draw = PixelDrawWireClonerAll;
    WireClonerAllBehaviour->behaviour = PixelBehaviourWire;

    PixelBehaviour *wireSplitterBehaviour = &behaviours[WireSplitter];
    wireSplitterBehaviour->input[0] = left;
    wireSplitterBehaviour->output[0] = down;
    wireSplitterBehaviour->output[1] = up;
    wireSplitterBehaviour->inputCount = 1;
    wireSplitterBehaviour->outputCount = 2;
    wireSplitterBehaviour->isGen = false;
    wireSplitterBehaviour->isMod = true;
    wireSplitterBehaviour->draw = PixelDrawWireSplitter;
    wireSplitterBehaviour->behaviour = PixelBehaviourSplitter;

    PixelBehaviour *wireSplitterRBehaviour = &behaviours[WireSplitterR];
    wireSplitterRBehaviour->input[0] = left;
    wireSplitterRBehaviour->output[0] = right;
    wireSplitterRBehaviour->output[1] = down;
    wireSplitterRBehaviour->inputCount = 1;
    wireSplitterRBehaviour->outputCount = 2;
    wireSplitterRBehaviour->isGen = false;
    wireSplitterRBehaviour->isMod = true;
    wireSplitterRBehaviour->draw = PixelDrawWireSplitterR;
    wireSplitterRBehaviour->behaviour = PixelBehaviourSplitter;

    PixelBehaviour *wireSplitterLBehaviour = &behaviours[WireSplitterL];
    wireSplitterLBehaviour->input[0] = left;
    wireSplitterLBehaviour->output[0] = right;
    wireSplitterLBehaviour->output[1] = up;
    wireSplitterLBehaviour->inputCount = 1;
    wireSplitterLBehaviour->outputCount = 2;
    wireSplitterLBehaviour->isGen = false;
    wireSplitterLBehaviour->isMod = true;
    wireSplitterLBehaviour->draw = PixelDrawWireSplitterL;
    wireSplitterLBehaviour->behaviour = PixelBehaviourSplitter;

    PixelBehaviour *wireSplitterAllBehaviour = &behaviours[WireSplitterAll];
    wireSplitterAllBehaviour->input[0] = left;
    wireSplitterAllBehaviour->output[0] = down;
    wireSplitterAllBehaviour->output[1] = up;
    wireSplitterAllBehaviour->output[2] = right;
    wireSplitterAllBehaviour->inputCount = 1;
    wireSplitterAllBehaviour->outputCount = 3;
    wireSplitterAllBehaviour->isGen = false;
    wireSplitterAllBehaviour->isMod = true;
    wireSplitterAllBehaviour->draw = PixelDrawWireSplitterAll;
    wireSplitterAllBehaviour->behaviour = PixelBehaviourSplitter;

    PixelBehaviour *wireRGBSplitterBehaviour = &behaviours[WireRGBSplitter];
    wireRGBSplitterBehaviour->input[0] = left;
    wireRGBSplitterBehaviour->output[0] = down;
    wireRGBSplitterBehaviour->output[1] = up;
    wireRGBSplitterBehaviour->output[2] = right;
    wireRGBSplitterBehaviour->inputCount = 1;
    wireRGBSplitterBehaviour->outputCount = 3;
    wireRGBSplitterBehaviour->isGen = false;
    wireRGBSplitterBehaviour->isMod = true;
    wireRGBSplitterBehaviour->draw = PixelDrawWireRGBSplitter;
    wireRGBSplitterBehaviour->behaviour = PixelBehaviourRGBSplitter;

    PixelBehaviour *wireCombinerBehaviour = &behaviours[WireCombiner];
    wireCombinerBehaviour->input[0] = down;
    wireCombinerBehaviour->input[1] = up;
    wireCombinerBehaviour->output[0] = right;
    wireCombinerBehaviour->inputCount = 2;
    wireCombinerBehaviour->outputCount = 1;
    wireCombinerBehaviour->isGen = false;
    wireCombinerBehaviour->isMod = true;
    wireCombinerBehaviour->draw = PixelDrawWireCombiner;
    wireCombinerBehaviour->behaviour = PixelBehaviourWire;

    PixelBehaviour *wireCombinerRBehaviour = &behaviours[WireCombinerR];
    wireCombinerRBehaviour->input[0] = left;
    wireCombinerRBehaviour->input[1] = down;
    wireCombinerRBehaviour->output[0] = right;
    wireCombinerRBehaviour->inputCount = 2;
    wireCombinerRBehaviour->outputCount = 1;
    wireCombinerRBehaviour->isGen = false;
    wireCombinerRBehaviour->isMod = true;
    wireCombinerRBehaviour->draw = PixelDrawWireCombinerR;
    wireCombinerRBehaviour->behaviour = PixelBehaviourWire;

    PixelBehaviour *wireCombinerLBehaviour = &behaviours[WireCombinerL];
    wireCombinerLBehaviour->input[0] = left;
    wireCombinerLBehaviour->input[1] = up;
    wireCombinerLBehaviour->output[0] = right;
    wireCombinerLBehaviour->inputCount = 2;
    wireCombinerLBehaviour->outputCount = 1;
    wireCombinerLBehaviour->isGen = false;
    wireCombinerLBehaviour->isMod = true;
    wireCombinerLBehaviour->draw = PixelDrawWireCombinerL;
    wireCombinerLBehaviour->behaviour = PixelBehaviourWire;

    PixelBehaviour *wireCombinerAllBehaviour = &behaviours[WireCombinerAll];
    wireCombinerAllBehaviour->input[0] = down;
    wireCombinerAllBehaviour->input[1] = up;
    wireCombinerAllBehaviour->input[2] = left;
    wireCombinerAllBehaviour->output[0] = right;
    wireCombinerAllBehaviour->inputCount = 3;
    wireCombinerAllBehaviour->outputCount = 1;
    wireCombinerAllBehaviour->isGen = false;
    wireCombinerAllBehaviour->isMod = true;
    wireCombinerAllBehaviour->draw = PixelDrawWireCombinerAll;
    wireCombinerAllBehaviour->behaviour = PixelBehaviourWire;

    PixelBehaviour *wireIntersectionBehaviour = &behaviours[WireIntersection];
    wireIntersectionBehaviour->input[0] = left;
    wireIntersectionBehaviour->input[1] = up;
    wireIntersectionBehaviour->output[0] = right;
    wireIntersectionBehaviour->output[1] = down;
    wireIntersectionBehaviour->inputCount = 2;
    wireIntersectionBehaviour->outputCount = 2;
    wireIntersectionBehaviour->isGen = false;
    wireIntersectionBehaviour->isMod = false;
    wireIntersectionBehaviour->draw = PixelDrawWireIntersection;
    wireIntersectionBehaviour->behaviour = PixelBehaviourIntersection;

    PixelBehaviour *wireForwardSenderBehaviour = &behaviours[WireForwardSender];
    wireForwardSenderBehaviour->input[0] = left;
    wireForwardSenderBehaviour->output[0] = forwards;
    wireForwardSenderBehaviour->inputCount = 1;
    wireForwardSenderBehaviour->outputCount = 1;
    wireForwardSenderBehaviour->isGen = false;
    wireForwardSenderBehaviour->isMod = false;
    wireForwardSenderBehaviour->draw = PixelDrawWireForwardSender;
    wireForwardSenderBehaviour->behaviour = PixelBehaviourWire;

    PixelBehaviour *wireForwardBehaviour = &behaviours[WireForward];
    wireForwardBehaviour->input[0] = backwards;
    wireForwardBehaviour->output[0] = forwards;
    wireForwardBehaviour->inputCount = 1;
    wireForwardBehaviour->outputCount = 1;
    wireForwardBehaviour->isGen = false;
    wireForwardBehaviour->isMod = false;
    wireForwardBehaviour->draw = PixelDrawWireForward;
    wireForwardBehaviour->behaviour = PixelBehaviourWire;

    PixelBehaviour *wireForwardRecieverBehaviour = &behaviours[WireForwardReciever];
    wireForwardRecieverBehaviour->input[0] = backwards;
    wireForwardRecieverBehaviour->output[0] = right;
    wireForwardRecieverBehaviour->inputCount = 1;
    wireForwardRecieverBehaviour->outputCount = 1;
    wireForwardRecieverBehaviour->isGen = false;
    wireForwardRecieverBehaviour->isMod = false;
    wireForwardRecieverBehaviour->draw = PixelDrawWireForwardReciever;
    wireForwardRecieverBehaviour->behaviour = PixelBehaviourWire;

    PixelBehaviour *wireBackwardSenderBehaviour = &behaviours[WireBackwardSender];
    wireBackwardSenderBehaviour->input[0] = left;
    wireBackwardSenderBehaviour->output[0] = backwards;
    wireBackwardSenderBehaviour->inputCount = 1;
    wireBackwardSenderBehaviour->outputCount = 1;
    wireBackwardSenderBehaviour->isGen = false;
    wireBackwardSenderBehaviour->isMod = false;
    wireBackwardSenderBehaviour->draw = PixelDrawWireBackwardSender;
    wireBackwardSenderBehaviour->behaviour = PixelBehaviourWire;

    PixelBehaviour *wireBackwardBehaviour = &behaviours[WireBackward];
    wireBackwardBehaviour->input[0] = forwards;
    wireBackwardBehaviour->output[0] = backwards;
    wireBackwardBehaviour->inputCount = 1;
    wireBackwardBehaviour->outputCount = 1;
    wireBackwardBehaviour->isGen = false;
    wireBackwardBehaviour->isMod = false;
    wireBackwardBehaviour->draw = PixelDrawWireBackward;
    wireBackwardBehaviour->behaviour = PixelBehaviourWire;

    PixelBehaviour *wireBackwardRecieverBehaviour = &behaviours[WireBackwardReciever];
    wireBackwardRecieverBehaviour->input[0] = forwards;
    wireBackwardRecieverBehaviour->output[0] = right;
    wireBackwardRecieverBehaviour->inputCount = 1;
    wireBackwardRecieverBehaviour->outputCount = 1;
    wireBackwardRecieverBehaviour->isGen = false;
    wireBackwardRecieverBehaviour->isMod = false;
    wireBackwardRecieverBehaviour->draw = PixelDrawWireBackwardReciever;
    wireBackwardRecieverBehaviour->behaviour = PixelBehaviourWire;

    PixelBehaviour *wireGateBehaviour = &behaviours[WireGate];
    wireGateBehaviour->input[0] = left;
    wireGateBehaviour->input[1] = down;
    wireGateBehaviour->input[2] = up;
    wireGateBehaviour->output[0] = right;
    wireGateBehaviour->inputCount = 3;
    wireGateBehaviour->outputCount = 1;
    wireGateBehaviour->isGen = false;
    wireGateBehaviour->isMod = true;
    wireGateBehaviour->draw = PixelDrawWireGate;
    wireGateBehaviour->behaviour = PixelBehaviourGate;

    PixelBehaviour *wireInverseGateBehaviour = &behaviours[WireInverseGate];
    wireInverseGateBehaviour->input[0] = left;
    wireInverseGateBehaviour->input[1] = down;
    wireInverseGateBehaviour->input[2] = up;
    wireInverseGateBehaviour->output[0] = right;
    wireInverseGateBehaviour->inputCount = 3;
    wireInverseGateBehaviour->outputCount = 1;
    wireInverseGateBehaviour->isGen = false;
    wireInverseGateBehaviour->isMod = true;
    wireInverseGateBehaviour->draw = PixelDrawWireInverseGate;
    wireInverseGateBehaviour->behaviour = PixelBehaviourInverseGate;

    PixelBehaviour *wireExclusiveGateBehaviour = &behaviours[WireExclusiveGate];
    wireExclusiveGateBehaviour->input[0] = left;
    wireExclusiveGateBehaviour->input[1] = down;
    wireExclusiveGateBehaviour->input[2] = up;
    wireExclusiveGateBehaviour->output[0] = right;
    wireExclusiveGateBehaviour->inputCount = 3;
    wireExclusiveGateBehaviour->outputCount = 1;
    wireExclusiveGateBehaviour->isGen = false;
    wireExclusiveGateBehaviour->isMod = true;
    wireExclusiveGateBehaviour->draw = PixelDrawWireExclusiveGate;
    wireExclusiveGateBehaviour->behaviour = PixelBehaviourExclusiveGate;

    PixelBehaviour *wireSubtractorBehaviour = &behaviours[WireSubtractor];
    wireSubtractorBehaviour->input[0] = left;
    wireSubtractorBehaviour->input[1] = down;
    wireSubtractorBehaviour->input[2] = up;
    wireSubtractorBehaviour->output[0] = right;
    wireSubtractorBehaviour->inputCount = 3;
    wireSubtractorBehaviour->outputCount = 1;
    wireSubtractorBehaviour->isGen = false;
    wireSubtractorBehaviour->isMod = true;
    wireSubtractorBehaviour->draw = PixelDrawWireSubtractor;
    wireSubtractorBehaviour->behaviour = PixelBehaviourSubtractor;

    PixelBehaviour *wireInverterBehaviour = &behaviours[WireInverter];
    wireInverterBehaviour->input[0] = left;
    wireInverterBehaviour->output[0] = right;
    wireInverterBehaviour->inputCount = 1;
    wireInverterBehaviour->outputCount = 1;
    wireInverterBehaviour->isGen = true;
    wireInverterBehaviour->isMod = true;
    wireInverterBehaviour->draw = PixelDrawWireInverter;
    wireInverterBehaviour->behaviour = PixelBehaviourInverter;

    PixelBehaviour *wireEqualsBehaviour = &behaviours[WireEquals];
    wireEqualsBehaviour->input[0] = down;
    wireEqualsBehaviour->input[1] = up;
    wireEqualsBehaviour->output[0] = right;
    wireEqualsBehaviour->inputCount = 2;
    wireEqualsBehaviour->outputCount = 1;
    wireEqualsBehaviour->isGen = false;
    wireEqualsBehaviour->isMod = true;
    wireEqualsBehaviour->draw = PixelDrawWireEquals;
    wireEqualsBehaviour->behaviour = PixelBehaviourEquals;

    PixelBehaviour *StorageBehaviour = &behaviours[Storage];
    StorageBehaviour->input[0] = left;
    StorageBehaviour->output[0] = right;
    StorageBehaviour->inputCount = 1;
    StorageBehaviour->outputCount = 1;
    StorageBehaviour->isGen = true;
    StorageBehaviour->isMod = true;
    StorageBehaviour->draw = PixelDrawStorage;
    StorageBehaviour->behaviour = PixelBehaviourBulb;
}