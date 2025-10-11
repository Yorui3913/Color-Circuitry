#include "common.h"

typedef enum
{
    Bulb,
    GeneratorWhite,
    GeneratorRed,
    GeneratorGreen,
    GeneratorBlue,
    Wire,
    WireCurveR,
    WireCurveL,
    WireIntersection,
    WireCombiner,
    WireCombinerR,
    WireCombinerL,
    WireCombinerAll,
    WireCloner,
    WireClonerR,
    WireClonerL,
    WireClonerAll,
    WireSplitter,
    WireSplitterR,
    WireSplitterL,
    WireSplitterAll,
    WireRGBSplitter,
    WireForwardSender,
    WireForward,
    WireForwardReciever,
    WireBackwardSender,
    WireBackward,
    WireBackwardReciever,
    WireGate,
    WireInverseGate,
    WireExclusiveGate,
    WireSubtractor,
    WireInverter,
    WireEquals,
    Storage,

    PixelTypeCount,
} PixelType;

typedef enum
{
    Right,
    Left,
    Down,
    Up,
    Forwards,
    Backwards,
} Direction;

typedef struct
{
    int x;
    int y;
    int z;
} Position;

typedef struct
{
    Position key;
    PixelType type;
    Direction dir;

    Color inpColor[6];
    bool inpUsed[6];

    uint8_t red;
    uint8_t green;
    uint8_t blue;

    uint8_t extraRed;
    uint8_t extraGreen;
    uint8_t extraBlue;

    UT_hash_handle hh;
} Pixel;

typedef struct
{
    Position key;
    PixelType type;

    UT_hash_handle hh;
} Generator;

typedef struct 
{
    Position pos;
    Position genPos;
} ModKey;

typedef struct 
{
    Position key;
    int count;
    ModKey *modKeys;

    UT_hash_handle hh;
} ModKeyHash;

typedef struct
{
    ModKey key;
    UT_hash_handle hh;
} Modifier;

typedef struct
{
    bool isGen;
    bool isMod;
    int inputCount;
    int outputCount;
    Position input[6];
    Position output[6];

    int selectorPositionX;
    int selectorPositionY;

    void (*draw)(Pixel pixel);
    void (*behaviour)(Pixel *pixel, Position genPos);
} PixelBehaviour;

#ifndef VARDEC_H
#define VARDEC_H 

extern int pixelSize;
extern int trueScreenWidth;
extern int trueScreenHeight;
extern int canvasHeight;
extern int screenWidth;
extern int screenHeight;

extern int screenPosX;
extern int screenPosY;
extern int screenPosZ;

extern int fps;
extern int tps;
extern int tpf;

extern Position right;
extern Position left;
extern Position down;
extern Position up;
extern Position forwards;
extern Position backwards;
extern Position posToIgnore;

extern Pixel *pixels;
extern Pixel *selectionPixels;
extern Generator *generators;
extern Generator *postGens;
extern Modifier *modifiers;
extern Modifier *oldMods;
extern ModKeyHash *modKeys;
extern PixelBehaviour behaviours[PixelTypeCount];

#endif

void InitBehaviours();
void DrawPixelBehaviour(Pixel pixel);
void ExecutePixelBehaviour(Pixel *pixel, Position genPos);
void PixelBehaviourGenerator(Generator gen, Color color);
void ExecuteGeneratorBehaviour(Generator gen);
void PixelBehaviourWire(Pixel *pixel, Position genPos);
void PixelBehaviourInverter(Pixel *pixel, Position genPos);

void AddPixel(Position pos, PixelType type, Direction dir);
Pixel *GetPixel(Position pos);
Generator *GetGenerator(Position pos, PixelType type);
void RemovePixel(Position pos);