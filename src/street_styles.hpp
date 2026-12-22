#pragma once
#include "street_pack.hpp"

// Facade families, in metres. The wall shader in street.metal turns each one into windows with depth,
// frames, glass, rooms and night light; street_buildings.hpp adds the parts that need real geometry.
// Proportions and colours follow the photographs of central Perth and South Perth credited in
// references/ATTRIBUTION.md. A building picks a family from its use, size and seed, or by name.
namespace street {
enum FacadeFlag { Curtain = 1, Slabs = 2, Arch = 4, Open = 8, Ribbon = 16, Fins = 32, Pointed = 64, Sash = 128, Trim = 256 };
enum GroundFloor { Same, Shopfront, Lobby, Arcade, Blank };

struct Style {
    const char *name;
    float bay = 3.2f, floor = 3.6f, window = .62f, y0 = .28f, y1 = .86f, recess = .16f;
    float mull = 1, transom = 0, frame = .05f;
    int flags = 0, wall = Render;
    float wallRGB[3] = {.80f, .78f, .74f};
    int span = Render;
    float spanRGB[3] = {-1, 0, 0}; // the wall colour unless set; with Trim, the stone of the dressings
    float glass[3] = {.30f, .36f, .38f}, mirror = .10f, frameRGB[3] = {.12f, .125f, .13f};
    int ground = Same;
    float groundH = 0, lit = .30f, blind = .35f, top = 0;
};
inline const Style styles[] = {
    {.name = "curtainBlue", .bay = 1.5f, .floor = 3.9f, .window = 1.f, .y0 = .22f, .y1 = .98f,
     .recess = .03f, .frame = .055f, .flags = Curtain, .span = Panel, .spanRGB = {.17f, .24f, .3f},
     .glass = {.2f, .3f, .38f}, .mirror = .3f, .frameRGB = {.42f, .45f, .47f}, .ground = Lobby,
     .groundH = 6.2f, .lit = .5f},
    {.name = "curtainGrey", .bay = 1.5f, .floor = 3.85f, .window = 1.f, .y0 = .24f, .y1 = .98f,
     .recess = .04f, .frame = .06f, .flags = Curtain, .span = Panel, .spanRGB = {.26f, .275f, .285f},
     .glass = {.26f, .3f, .32f}, .mirror = .24f, .frameRGB = {.58f, .59f, .59f}, .ground = Lobby,
     .groundH = 5.8f, .lit = .5f},
    {.name = "curtainGreen", .bay = 1.5f, .floor = 3.9f, .window = 1.f, .y0 = .2f, .y1 = .98f,
     .recess = .04f, .frame = .06f, .flags = Curtain, .span = Panel, .spanRGB = {.18f, .28f, .265f},
     .glass = {.22f, .36f, .33f}, .mirror = .26f, .frameRGB = {.5f, .53f, .51f}, .ground = Lobby,
     .groundH = 5.4f, .lit = .45f},
    {.name = "curtainBronze", .bay = 1.5f, .floor = 3.7f, .window = 1.f, .y0 = .26f, .y1 = .98f,
     .recess = .05f, .frame = .07f, .flags = Curtain, .span = Panel, .spanRGB = {.22f, .16f, .115f},
     .glass = {.3f, .215f, .14f}, .mirror = .26f, .frameRGB = {.2f, .15f, .11f}, .ground = Lobby,
     .groundH = 5.f, .lit = .4f},
    {.name = "curtainFins", .bay = 1.5f, .floor = 3.85f, .window = 1.f, .y0 = .16f, .y1 = .98f,
     .recess = .05f, .frame = .1f, .flags = Curtain | Fins, .span = Panel, .spanRGB = {.62f, .64f, .65f},
     .glass = {.27f, .33f, .36f}, .mirror = .2f, .frameRGB = {.86f, .86f, .85f}, .ground = Lobby,
     .groundH = 7.f, .lit = .5f},
    {.name = "curtainClear", .bay = 1.5f, .floor = 3.9f, .window = 1.f, .y0 = .1f, .y1 = .97f,
     .recess = .03f, .flags = Curtain, .span = Panel, .spanRGB = {.5f, .52f, .53f},
     .glass = {.46f, .55f, .56f}, .mirror = .16f, .frameRGB = {.66f, .67f, .67f}, .ground = Lobby,
     .groundH = 6.5f, .lit = .55f},
    {.name = "ribbonWhite", .bay = 1.6f, .floor = 3.65f, .window = 1.f, .y0 = .36f, .y1 = .9f,
     .recess = .22f, .flags = Ribbon, .wall = Precast, .wallRGB = {.86f, .84f, .79f},
     .glass = {.22f, .27f, .29f}, .mirror = .16f, .ground = Shopfront, .groundH = 4.4f},
    {.name = "ribbonTan", .bay = 1.6f, .window = 1.f, .y0 = .38f, .y1 = .9f, .recess = .25f, .flags = Ribbon,
     .wall = Precast, .wallRGB = {.72f, .61f, .47f}, .glass = {.24f, .21f, .17f}, .mirror = .2f,
     .frameRGB = {.19f, .15f, .11f}, .ground = Lobby, .groundH = 4.6f},
    {.name = "ribbonGrey", .bay = 1.5f, .floor = 3.7f, .window = 1.f, .y0 = .34f, .y1 = .92f, .recess = .1f,
     .flags = Ribbon, .wall = Panel, .wallRGB = {.6f, .61f, .61f}, .glass = {.2f, .25f, .28f},
     .mirror = .22f, .ground = Lobby, .groundH = 5.f},
    {.name = "gridWhite", .bay = 3.f, .window = .72f, .y0 = .2f, .y1 = .88f, .recess = .55f, .mull = 2.f,
     .wall = Precast, .wallRGB = {.87f, .855f, .81f}, .glass = {.2f, .24f, .26f}, .mirror = .15f,
     .ground = Shopfront, .groundH = 4.4f},
    {.name = "gridBrown", .bay = 2.7f, .window = .7f, .y0 = .22f, .y1 = .9f, .recess = .45f, .mull = 2.f,
     .wall = Precast, .wallRGB = {.6f, .49f, .38f}, .glass = {.22f, .18f, .14f}, .mirror = .18f,
     .frameRGB = {.15f, .12f, .1f}, .ground = Lobby, .groundH = 4.8f},
    {.name = "gridStone", .floor = 3.8f, .window = .66f, .y0 = .18f, .y1 = .9f, .recess = .35f, .mull = 2.f,
     .wall = Granite, .wallRGB = {.92f, .8f, .74f}, .glass = {.2f, .25f, .3f}, .mirror = .24f,
     .ground = Lobby, .groundH = 6.f},
    {.name = "piers", .bay = 1.8f, .floor = 3.65f, .window = .74f, .y0 = .02f, .y1 = .98f, .recess = .48f,
     .wall = Precast, .wallRGB = {.82f, .8f, .755f}, .span = Panel, .spanRGB = {.2f, .2f, .2f},
     .glass = {.19f, .22f, .24f}, .mirror = .17f, .ground = Lobby, .groundH = 5.2f},
    {.name = "piersDark", .bay = 1.8f, .floor = 3.65f, .window = .7f, .y0 = .02f, .y1 = .98f, .recess = .42f,
     .wall = Precast, .wallRGB = {.42f, .39f, .355f}, .span = Panel, .spanRGB = {.13f, .125f, .12f},
     .glass = {.17f, .17f, .17f}, .mirror = .2f, .ground = Lobby, .groundH = 5.2f},
    {.name = "flatsWhite", .bay = 3.8f, .floor = 3.05f, .window = .8f, .y0 = .04f, .y1 = .84f, .recess = .2f,
     .mull = 3.f, .flags = Slabs, .wallRGB = {.9f, .885f, .85f}, .glass = {.26f, .33f, .36f}, .mirror = .13f,
     .ground = Lobby, .groundH = 4.2f, .lit = .34f, .blind = .5f},
    {.name = "flatsGrey", .bay = 4.f, .floor = 3.1f, .window = .84f, .y0 = .03f, .recess = .2f, .mull = 3.f,
     .flags = Slabs, .wallRGB = {.6f, .6f, .59f}, .glass = {.23f, .29f, .32f}, .mirror = .16f,
     .ground = Lobby, .groundH = 4.2f, .lit = .34f, .blind = .5f},
    {.name = "flatsTan", .bay = 3.6f, .floor = 3.f, .window = .72f, .y0 = .05f, .y1 = .84f, .recess = .2f,
     .mull = 2.f, .flags = Slabs, .wallRGB = {.79f, .69f, .55f}, .glass = {.25f, .29f, .3f}, .mirror = .12f,
     .ground = Lobby, .groundH = 3.8f, .lit = .32f, .blind = .55f},
    {.name = "flatsGlass", .bay = 3.4f, .floor = 3.15f, .window = 1.f, .y0 = .06f, .y1 = .92f,
     .recess = .08f, .mull = 2.f, .flags = Slabs, .wall = Panel, .wallRGB = {.86f, .86f, .84f},
     .glass = {.25f, .33f, .37f}, .mirror = .22f, .ground = Lobby, .groundH = 5.f, .lit = .36f,
     .blind = .45f},
    {.name = "walkupBrick", .bay = 3.4f, .floor = 2.85f, .window = .52f, .y0 = .32f, .y1 = .82f,
     .recess = .1f, .mull = 2.f, .wall = Brick, .wallRGB = {1.f, 1.f, 1.f}, .glass = {.27f, .3f, .31f},
     .frameRGB = {.78f, .77f, .74f}, .blind = .6f},
    {.name = "walkupCream", .bay = 3.4f, .floor = 2.85f, .window = .55f, .y0 = .3f, .y1 = .82f,
     .recess = .1f, .mull = 2.f, .wall = CreamBrick, .wallRGB = {1.f, 1.f, 1.f}, .glass = {.27f, .3f, .31f},
     .frameRGB = {.82f, .81f, .78f}, .blind = .6f},
    {.name = "walkupRender", .bay = 3.6f, .floor = 2.95f, .window = .6f, .y0 = .12f, .y1 = .82f,
     .recess = .14f, .mull = 2.f, .wallRGB = {.86f, .83f, .77f}, .glass = {.25f, .3f, .32f}, .blind = .55f},
    {.name = "hotelGrid", .bay = 3.9f, .floor = 3.15f, .window = .58f, .y0 = .2f, .y1 = .82f, .recess = .18f,
     .mull = 2.f, .wall = Precast, .wallRGB = {.8f, .775f, .72f}, .glass = {.23f, .28f, .31f},
     .mirror = .15f, .ground = Lobby, .groundH = 5.5f, .lit = .42f, .blind = .5f},
    {.name = "hotelGlass", .bay = 1.95f, .floor = 3.2f, .window = 1.f, .y0 = .2f, .y1 = .96f, .recess = .05f,
     .flags = Curtain, .span = Panel, .spanRGB = {.34f, .36f, .37f}, .glass = {.25f, .32f, .36f},
     .mirror = .24f, .frameRGB = {.46f, .47f, .47f}, .ground = Lobby, .groundH = 6.f, .lit = .4f,
     .blind = .4f},
    {.name = "houseBrick", .bay = 3.9f, .floor = 2.8f, .window = .46f, .y0 = .3f, .y1 = .78f, .recess = .1f,
     .mull = 2.f, .flags = Sash, .wall = Brick, .wallRGB = {1.f, 1.f, 1.f}, .frameRGB = {.9f, .89f, .86f},
     .lit = .32f, .blind = .6f},
    {.name = "houseCream", .bay = 4.1f, .floor = 2.8f, .window = .48f, .y1 = .78f, .recess = .1f,
     .mull = 2.f, .flags = Sash, .wall = CreamBrick, .wallRGB = {1.f, 1.f, 1.f},
     .frameRGB = {.9f, .89f, .86f}, .lit = .32f, .blind = .6f},
    {.name = "houseRender", .bay = 4.2f, .floor = 2.9f, .window = .56f, .y0 = .1f, .y1 = .8f, .recess = .12f,
     .mull = 2.f, .wallRGB = {.91f, .89f, .85f}, .lit = .34f, .blind = .5f},
    {.name = "houseLime", .bay = 4.f, .floor = 3.1f, .window = .38f, .y0 = .26f, .y1 = .8f, .flags = Sash,
     .wall = Limestone, .wallRGB = {1.f, 1.f, 1.f}, .frameRGB = {.88f, .87f, .83f}, .blind = .55f},
    {.name = "houseGrey", .bay = 4.4f, .floor = 2.95f, .window = .6f, .y0 = .06f, .y1 = .84f, .recess = .12f,
     .mull = 3.f, .wallRGB = {.56f, .56f, .55f}, .lit = .34f, .blind = .4f},
    {.name = "shopRender", .bay = 3.4f, .floor = 3.7f, .window = .46f, .y0 = .3f, .y1 = .8f, .recess = .14f,
     .mull = 2.f, .wallRGB = {.85f, .82f, .75f}, .ground = Shopfront, .groundH = 4.f},
    {.name = "shopBrick", .floor = 3.7f, .window = .44f, .y1 = .8f, .transom = .55f, .wall = Brick,
     .wallRGB = {1.f, 1.f, 1.f}, .frameRGB = {.86f, .84f, .79f}, .ground = Shopfront, .groundH = 4.f,
     .lit = .25f},
    {.name = "shopModern", .bay = 2.4f, .floor = 3.9f, .window = .92f, .y0 = .08f, .y1 = .9f, .recess = .1f,
     .wall = Panel, .wallRGB = {.36f, .37f, .38f}, .ground = Shopfront, .groundH = 4.4f, .lit = .5f},
    {.name = "heritageCream", .bay = 2.9f, .floor = 4.1f, .window = .42f, .y0 = .22f, .y1 = .8f,
     .recess = .26f, .transom = .52f, .flags = Sash, .wallRGB = {.88f, .81f, .65f},
     .frameRGB = {.93f, .92f, .88f}, .ground = Shopfront, .groundH = 4.3f, .lit = .2f, .top = 1.1f},
    {.name = "heritageBrick", .bay = 2.8f, .floor = 4.f, .window = .42f, .y0 = .2f, .y1 = .78f,
     .recess = .26f, .transom = .52f, .flags = Arch | Sash | Trim, .wall = Brick, .wallRGB = {.95f, .92f, .90f},
     .spanRGB = {.88f, .83f, .73f}, .frameRGB = {.92f, .9f, .85f}, .ground = Shopfront, .groundH = 4.2f, .lit = .2f,
     .top = 1.1f},
    {.name = "heritageStone", .bay = 3.1f, .floor = 4.3f, .window = .44f, .y0 = .18f, .y1 = .8f,
     .recess = .34f, .transom = .5f, .flags = Arch | Sash, .wall = Ashlar, .wallRGB = {1.f, 1.09f, 1.24f},
     .frameRGB = {.2f, .19f, .17f}, .ground = Arcade, .groundH = 5.2f, .lit = .25f, .top = 1.3f},
    {.name = "heritageWhite", .bay = 2.8f, .floor = 4.f, .window = .44f, .y0 = .22f, .y1 = .8f,
     .recess = .24f, .transom = .5f, .flags = Sash, .wallRGB = {.93f, .92f, .89f},
     .frameRGB = {.18f, .2f, .19f}, .ground = Shopfront, .groundH = 4.2f, .lit = .2f, .top = 1.f},
    {.name = "civicPlain", .bay = 3.6f, .floor = 3.7f, .window = .58f, .y0 = .26f, .y1 = .84f,
     .recess = .15f, .mull = 2.f, .wall = CreamBrick, .wallRGB = {.95f, .92f, .86f}},
    {.name = "civicConcrete", .bay = 3.6f, .floor = 3.9f, .window = .6f, .y0 = .22f, .y1 = .82f,
     .recess = .55f, .mull = 2.f, .wall = Precast, .wallRGB = {.76f, .74f, .69f}, .lit = .35f},
    {.name = "church", .bay = 4.4f, .floor = 8.f, .window = .26f, .y1 = .78f, .recess = .35f,
     .flags = Arch | Pointed | Trim, .wall = Brick, .wallRGB = {.97f, .94f, .91f}, .spanRGB = {.88f, .81f, .68f}, .glass = {.24f, .19f, .24f}, .mirror = .06f, .lit = .15f,
     .blind = 0},
    {.name = "churchStone", .bay = 4.6f, .floor = 9.f, .window = .28f, .y0 = .25f, .y1 = .8f, .recess = .42f,
     .flags = Arch | Pointed | Trim, .wall = Ashlar, .wallRGB = {.96f, 1.03f, 1.12f}, .spanRGB = {.93f, .88f, .76f}, .glass = {.22f, .19f, .26f},
     .mirror = .06f, .lit = .15f, .blind = 0},
    {.name = "carpark", .bay = 5.4f, .floor = 3.f, .window = 1.f, .y0 = .36f, .y1 = .92f, .recess = 1.2f,
     .mull = 0, .flags = Open | Ribbon, .wall = Precast, .wallRGB = {.72f, .7f, .66f}, .lit = .9f,
     .blind = 0},
    {.name = "warehouse", .bay = 6.f, .floor = 6.f, .window = .3f, .y0 = .5f, .y1 = .7f, .recess = .06f,
     .mull = 3.f, .wall = Corrugated, .wallRGB = {.78f, .77f, .72f}, .lit = .2f, .blind = 0},
    {.name = "shed", .bay = 3.4f, .floor = 3.f, .window = .25f, .y0 = .45f, .y1 = .75f, .recess = .05f,
     .wall = Corrugated, .wallRGB = {.8f, .78f, .72f}, .lit = .05f, .blind = .5f},
    {.name = "plain", .bay = 6.f, .floor = 4.f, .window = 0, .wallRGB = {.74f, .72f, .68f}, .lit = 0},
    {.name = "centralPark", .bay = 1.5f, .floor = 3.85f, .window = 1.f, .y0 = .3f, .y1 = .97f,
     .recess = .05f, .frame = .07f, .flags = Curtain, .span = Granite, .spanRGB = {.62f, .6f, .6f},
     .glass = {.3f, .35f, .38f}, .mirror = .25f, .frameRGB = {.6f, .6f, .6f}, .ground = Lobby,
     .groundH = 8.f, .lit = .5f},
    {.name = "bhp", .bay = 1.5f, .floor = 4.f, .window = 1.f, .y0 = .12f, .y1 = .97f, .recess = .04f,
     .frame = .06f, .flags = Curtain, .span = Panel, .spanRGB = {.5f, .53f, .55f},
     .glass = {.29f, .37f, .41f}, .mirror = .24f, .frameRGB = {.72f, .74f, .74f}, .ground = Lobby,
     .groundH = 10.f, .lit = .55f},
    {.name = "palace", .bay = 1.6f, .floor = 3.8f, .window = 1.f, .y0 = .2f, .y1 = .98f, .recess = .03f,
     .flags = Curtain, .span = Panel, .spanRGB = {.15f, .27f, .37f}, .glass = {.17f, .31f, .42f},
     .mirror = .36f, .frameRGB = {.66f, .7f, .72f}, .ground = Lobby, .groundH = 9.f, .lit = .5f},
    {.name = "qv1", .bay = 3.f, .floor = 3.75f, .window = .84f, .y0 = .2f, .y1 = .9f, .recess = .35f,
     .mull = 2.f, .wall = Granite, .wallRGB = {1.02f, .82f, .74f}, .glass = {.17f, .24f, .3f},
     .mirror = .28f, .frameRGB = {.24f, .25f, .26f}, .ground = Lobby, .groundH = 9.f, .lit = .5f},
    {.name = "exchange", .bay = 1.5f, .floor = 3.7f, .window = 1.f, .y0 = .24f, .y1 = .97f, .recess = .04f,
     .flags = Curtain, .span = Panel, .spanRGB = {.17f, .22f, .27f}, .glass = {.19f, .26f, .33f},
     .mirror = .32f, .frameRGB = {.36f, .4f, .43f}, .ground = Lobby, .groundH = 7.f, .lit = .5f},
    {.name = "allendale", .bay = 2.9f, .floor = 3.7f, .window = .6f, .y0 = .3f, .y1 = .84f, .recess = .14f,
     .wall = Panel, .wallRGB = {.8f, .8f, .79f}, .glass = {.15f, .16f, .17f}, .mirror = .2f, .ground = Lobby,
     .groundH = 8.f, .lit = .45f},
    {.name = "martins", .bay = 1.8f, .window = .76f, .y0 = .04f, .y1 = .96f, .recess = .4f, .wall = Precast,
     .wallRGB = {.6f, .47f, .34f}, .span = Panel, .spanRGB = {.24f, .17f, .11f}, .glass = {.33f, .23f, .14f},
     .mirror = .25f, .frameRGB = {.2f, .15f, .1f}, .ground = Lobby, .groundH = 8.f, .lit = .4f},
    {.name = "council", .bay = 2.75f, .floor = 3.75f, .window = .94f, .y0 = .08f, .y1 = .92f, .recess = 1.1f,
     .mull = 2.f, .wallRGB = {.95f, .95f, .93f}, .glass = {.27f, .34f, .37f}, .mirror = .14f,
     .ground = Lobby, .groundH = 5.5f, .lit = .5f},
    {.name = "malcolm", .bay = 1.5f, .floor = 4.3f, .window = 1.f, .y0 = .06f, .y1 = .98f, .recess = .06f,
     .frame = .14f, .flags = Curtain | Fins, .span = Panel, .spanRGB = {.62f, .64f, .64f},
     .glass = {.28f, .34f, .37f}, .mirror = .2f, .frameRGB = {.8f, .81f, .8f}, .ground = Lobby,
     .groundH = 11.f, .lit = .5f},
    {.name = "mia", .bay = 1.5f, .floor = 4.f, .window = 1.f, .y0 = .08f, .y1 = .97f, .recess = .04f,
     .frame = .07f, .flags = Curtain | Fins, .span = Panel, .spanRGB = {.42f, .45f, .46f},
     .glass = {.34f, .42f, .44f}, .mirror = .18f, .frameRGB = {.55f, .57f, .57f}, .ground = Lobby,
     .groundH = 9.f, .lit = .55f},
    {.name = "chevron", .bay = 1.5f, .floor = 4.1f, .window = 1.f, .y0 = .1f, .y1 = .97f, .recess = .05f,
     .frame = .09f, .flags = Curtain | Fins, .span = Panel, .spanRGB = {.55f, .57f, .58f},
     .glass = {.29f, .36f, .39f}, .mirror = .22f, .frameRGB = {.84f, .85f, .84f}, .ground = Lobby,
     .groundH = 12.f, .lit = .55f},
    {.name = "ritz", .bay = 2.1f, .floor = 3.35f, .window = 1.f, .y0 = .08f, .y1 = .95f, .recess = .06f,
     .flags = Slabs, .wall = Panel, .wallRGB = {.76f, .74f, .69f}, .glass = {.27f, .33f, .35f},
     .mirror = .24f, .frameRGB = {.4f, .4f, .39f}, .ground = Lobby, .groundH = 7.f, .lit = .42f,
     .blind = .4f},
    {.name = "civicHeart", .floor = 3.25f, .window = 1.f, .y0 = .05f, .y1 = .93f, .recess = .1f, .mull = 2.f,
     .flags = Slabs, .wall = Panel, .wallRGB = {.9f, .9f, .88f}, .glass = {.24f, .32f, .37f}, .mirror = .24f,
     .ground = Lobby, .groundH = 5.5f, .lit = .38f, .blind = .4f},
    {.name = "treasury", .bay = 3.f, .floor = 4.6f, .window = .4f, .y0 = .18f, .y1 = .8f, .recess = .34f,
     .transom = .5f, .flags = Sash | Trim, .wall = Brick, .wallRGB = {.84f, .88f, .92f},
     .spanRGB = {.80f, .78f, .72f}, .frameRGB = {.16f, .17f, .18f}, .ground = Arcade, .groundH = 5.f, .top = 1.4f},
    {.name = "gpo", .bay = 4.2f, .floor = 4.9f, .window = .46f, .y0 = .14f, .y1 = .82f, .recess = .55f,
     .mull = 2.f, .transom = .5f, .flags = Sash, .wall = Ashlar, .wallRGB = {1.02f, 1.12f, 1.30f},
     .frameRGB = {.18f, .17f, .15f}, .ground = Arcade, .groundH = 7.5f, .top = 1.8f},
    {.name = "dumas", .bay = 1.8f, .window = .82f, .y0 = .26f, .y1 = .94f, .recess = .35f, .wall = Precast,
     .wallRGB = {.85f, .84f, .8f}, .span = Panel, .spanRGB = {.4f, .45f, .46f}, .glass = {.22f, .28f, .31f},
     .mirror = .14f, .ground = Lobby, .groundH = 5.f, .lit = .45f},
    {.name = "concertHall", .bay = 5.4f, .floor = 12.f, .window = .5f, .y0 = .02f, .y1 = .7f, .recess = 1.4f,
     .mull = 4.f, .wall = Precast, .wallRGB = {.93f, .92f, .87f}, .glass = {.15f, .16f, .17f}, .lit = .6f,
     .blind = 0},
    {.name = "gallery", .bay = 8.f, .floor = 7.f, .window = .16f, .y0 = .1f, .y1 = .8f, .recess = .8f,
     .wall = Precast, .wallRGB = {.72f, .69f, .62f}, .glass = {.12f, .13f, .14f}, .lit = .4f, .blind = 0},
    {.name = "arena", .bay = 6.2f, .floor = 5.2f, .window = .34f, .y0 = .2f, .y1 = .82f, .recess = .5f,
     .wall = Panel, .wallRGB = {.36f, .40f, .46f}, .span = Panel, .spanRGB = {.60f, .55f, .47f},
     .glass = {.14f, .22f, .32f}, .mirror = .3f, .ground = Lobby, .groundH = 7.f, .lit = .5f, .blind = 0},
    {.name = "classical", .bay = 3.6f, .floor = 4.8f, .window = .38f, .y0 = .18f, .y1 = .8f, .recess = .4f, .transom = .5f,
     .flags = Sash | Trim, .wallRGB = {.92f, .90f, .84f}, .spanRGB = {.96f, .94f, .89f}, .frameRGB = {.18f, .19f, .19f},
     .ground = Arcade, .groundH = 5.2f, .lit = .3f, .top = 1.2f},
    {.name = "townHall", .bay = 2.9f, .floor = 4.2f, .window = .40f, .y0 = .14f, .y1 = .84f, .recess = .3f, .mull = 2.f,
     .flags = Arch | Pointed | Sash | Trim, .wall = Brick, .wallRGB = {1.f, .93f, .87f}, .spanRGB = {.95f, .93f, .87f},
     .frameRGB = {.93f, .92f, .88f}, .ground = Arcade, .groundH = 5.3f, .lit = .3f},
    {.name = "cathedralRender", .bay = 3.6f, .floor = 8.f, .window = .24f, .y0 = .25f, .y1 = .82f, .recess = .35f,
     .flags = Arch | Pointed | Trim, .wall = Limestone, .wallRGB = {1.05f, .99f, .94f}, .spanRGB = {.95f, .88f, .72f},
     .glass = {.22f, .19f, .26f}, .mirror = .06f, .lit = .15f, .blind = 0},
    {.name = "drum", .bay = 2.6f, .floor = 3.4f, .window = .86f, .y0 = .1f, .y1 = .97f, .recess = .9f, .mull = 2.f,
     .wall = Precast, .wallRGB = {1.f, .97f, .88f}, .glass = {.12f, .14f, .16f}, .mirror = .16f, .lit = .35f, .blind = 0},
    {.name = "museumOld", .bay = 3.6f, .floor = 5.f, .window = .46f, .y0 = .16f, .y1 = .84f, .recess = .5f, .mull = 2.f,
     .transom = .6f, .flags = Arch | Sash | Trim, .wall = Brick, .wallRGB = {1.f, .93f, .88f}, .spanRGB = {.90f, .83f, .68f},
     .frameRGB = {.3f, .28f, .25f}, .ground = Arcade, .groundH = 5.5f, .lit = .3f, .top = .9f},
    {.name = "museumGlass", .bay = 1.8f, .floor = 5.4f, .window = 1.f, .y0 = .02f, .y1 = .99f, .recess = .04f,
     .flags = Curtain, .span = Panel, .spanRGB = {.20f, .33f, .36f}, .glass = {.20f, .36f, .40f}, .mirror = .24f,
     .frameRGB = {.20f, .24f, .26f}, .ground = Lobby, .groundH = 6.f, .lit = .6f, .blind = 0},
    {.name = "parliament", .bay = 3.75f, .floor = 4.2f, .window = .70f, .y0 = .20f, .y1 = .90f, .recess = .42f,
     .mull = 3.f, .wall = Ashlar, .wallRGB = {1.13f, 1.31f, 1.68f}, .glass = {.09f, .11f, .14f}, .mirror = .17f,
     .frameRGB = {.80f, .79f, .76f}, .lit = .35f, .blind = .2f},
    {.name = "stoneArch", .bay = 3.9f, .floor = 5.4f, .window = .40f, .y0 = .20f, .y1 = .82f, .recess = .35f,
     .transom = .5f, .flags = Arch | Sash, .wall = Ashlar, .wallRGB = {1.10f, 1.25f, 1.60f}, .glass = {.10f, .13f, .12f},
     .mirror = .08f, .frameRGB = {.10f, .19f, .15f}, .lit = .2f, .blind = .5f},
    {.name = "stoneSash", .bay = 3.9f, .floor = 4.8f, .window = .34f, .y0 = .22f, .y1 = .74f, .recess = .3f,
     .transom = .5f, .flags = Sash, .wall = Ashlar, .wallRGB = {1.10f, 1.25f, 1.60f}, .glass = {.10f, .13f, .14f},
     .mirror = .1f, .frameRGB = {.10f, .19f, .15f}, .lit = .2f, .blind = .5f},
    {.name = "stoneLoggia", .bay = 4.3f, .floor = 6.4f, .window = .62f, .y0 = .12f, .y1 = .84f, .recess = .75f,
     .flags = Arch, .wall = Ashlar, .wallRGB = {1.10f, 1.25f, 1.60f}, .glass = {.06f, .10f, .085f}, .mirror = .06f,
     .frameRGB = {.09f, .17f, .13f}, .lit = .25f, .blind = 0},
    {.name = "schoolBrick", .bay = 3.5f, .floor = 5.2f, .window = .52f, .y0 = .20f, .y1 = .74f, .recess = .2f, .mull = 2.f,
     .transom = .5f, .flags = Sash | Trim, .wall = Brick, .wallRGB = {.98f, .84f, .78f}, .spanRGB = {.93f, .92f, .88f},
     .frameRGB = {.93f, .92f, .89f}, .lit = .3f, .blind = .3f},
    {.name = "hospital", .bay = 2.9f, .floor = 3.65f, .window = .40f, .y0 = .34f, .y1 = .80f, .recess = .14f, .mull = 2.f,
     .transom = .5f, .flags = Sash, .wall = CreamBrick, .wallRGB = {1.f, .82f, .74f}, .glass = {.13f, .16f, .18f},
     .frameRGB = {.86f, .85f, .82f}, .lit = .5f, .blind = .45f},
    {.name = "ecu", .bay = 1.6f, .floor = 4.1f, .window = 1.f, .y0 = .10f, .y1 = .97f, .recess = .06f, .frame = .10f,
     .flags = Curtain | Fins, .span = Panel, .spanRGB = {.50f, .47f, .41f}, .glass = {.19f, .24f, .28f}, .mirror = .2f,
     .frameRGB = {.80f, .75f, .64f}, .ground = Lobby, .groundH = 7.f, .lit = .65f, .blind = .1f},
    {.name = "standBack", .bay = 6.f, .floor = 4.2f, .window = .55f, .y0 = .3f, .y1 = .82f, .recess = .5f, .mull = 3.f,
     .wallRGB = {.90f, .90f, .88f}, .glass = {.12f, .15f, .17f}, .mirror = .14f, .lit = .15f, .blind = 0},
    {.name = "pavilion", .bay = 2.4f, .floor = 4.4f, .window = .94f, .y0 = .06f, .y1 = .90f, .recess = .5f, .wall = Panel,
     .wallRGB = {.90f, .90f, .88f}, .glass = {.16f, .21f, .24f}, .mirror = .18f, .frameRGB = {.25f, .25f, .25f},
     .ground = Lobby, .groundH = 4.6f, .lit = .5f, .blind = .1f},
    {.name = "tudor", .bay = 2.3f, .floor = 3.3f, .window = .56f, .y0 = .3f, .y1 = .82f, .recess = .08f,
     .mull = 3.f, .transom = .5f, .flags = Sash, .wallRGB = {.93f, .88f, .75f}, .frameRGB = {.13f, .09f, .06f},
     .ground = Shopfront, .groundH = 3.6f, .lit = .3f},
};
constexpr int styleCount = int(std::size(styles));
inline int styleNamed(const char *name) {
    for (int i = 0; i < styleCount; ++i)
        if (!strcmp(styles[i].name, name))
            return i;
    throw std::runtime_error(std::string("Unknown facade ") + name);
}
// Eight float4 per style for the shader, in the order street.metal unpacks them.
inline std::vector<simd_float4> styleTable() {
    std::vector<simd_float4> t;
    for (const Style &s : styles) {
        const float *span = s.spanRGB[0] < 0 ? s.wallRGB : s.spanRGB;
        t.push_back(simd_float4{s.bay, s.floor, s.window, s.recess});
        t.push_back(simd_float4{s.y0, s.y1, s.mull, s.transom});
        t.push_back(simd_float4{s.frame, float(s.flags), float(s.wall), float(s.span)});
        t.push_back(simd_float4{s.wallRGB[0], s.wallRGB[1], s.wallRGB[2], float(s.ground)});
        t.push_back(simd_float4{span[0], span[1], span[2], s.mirror});
        t.push_back(simd_float4{s.glass[0], s.glass[1], s.glass[2], s.blind});
        t.push_back(simd_float4{s.frameRGB[0], s.frameRGB[1], s.frameRGB[2], s.lit});
        t.push_back(simd_float4{s.groundH, span == s.wallRGB ? 0.f : 1.f, 0, 0});
    }
    return t;
}

enum Use { House, Walkup, Tower, CurtainWall, RibbonOffice, GridOffice, ShopRow, Heritage, Shed, Civic, Church,
           Parking, Canopy, Hotel, Warehouse, Special };
inline int pickStyle(int use, float r) {
    struct Choice { const char *name; int weight; };
    static const std::vector<Choice> table[] = {
        {{"houseBrick", 34}, {"houseCream", 16}, {"houseRender", 26}, {"houseLime", 6}, {"houseGrey", 10}},
        {{"walkupBrick", 34}, {"walkupCream", 26}, {"walkupRender", 40}},
        {{"flatsWhite", 30}, {"flatsGrey", 24}, {"flatsTan", 14}, {"flatsGlass", 32}},
        {{"curtainBlue", 26}, {"curtainGrey", 24}, {"curtainGreen", 12}, {"curtainBronze", 9}, {"curtainFins", 15}, {"curtainClear", 14}},
        {{"ribbonWhite", 40}, {"ribbonTan", 26}, {"ribbonGrey", 34}},
        {{"gridWhite", 28}, {"gridBrown", 18}, {"gridStone", 12}, {"piers", 26}, {"piersDark", 16}},
        {{"shopRender", 42}, {"shopBrick", 26}, {"shopModern", 32}},
        {{"heritageCream", 34}, {"heritageBrick", 34}, {"heritageStone", 8}, {"heritageWhite", 24}},
        {{"shed", 60}, {"plain", 40}},
        {{"civicPlain", 55}, {"civicConcrete", 45}},
        {{"church", 1}},
        {{"carpark", 1}},
        {{"plain", 1}},
        {{"hotelGrid", 60}, {"hotelGlass", 40}},
        {{"warehouse", 1}},
        {{"plain", 1}}};
    const auto &list = table[std::clamp(use, 0, 15)];
    int total = 0;
    for (auto &c : list) total += c.weight;
    float at = r * total;
    for (auto &c : list)
        if ((at -= c.weight) < 0)
            return styleNamed(c.name);
    return styleNamed(list[0].name);
}
} // namespace street
