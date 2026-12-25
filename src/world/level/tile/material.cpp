
#include "world/level/tile/material.h"
#include "world/level/material/material_color.h"

#define C(n) MaterialColor::n

const Material Material::air             (C(NONE),  0,   0,    0,     0,    0,   0,     1,          1);
const Material Material::grass           (C(GRASS), 1,   1,    1,     0,    0,   0,     1,          0);
const Material Material::dirt            (C(DIRT),  1,   1,    1,     0,    0,   0,     1,          0);
const Material Material::wood            (C(WOOD),  1,   1,    1,     0,    1,   0,     1,          0);
const Material Material::stone           (C(STONE), 1,   1,    1,     0,    0,   0,     0,          0);
const Material Material::metal           (C(METAL), 1,   1,    1,     0,    0,   0,     0,          0);
const Material Material::water           (C(WATER), 0,   1,    0,     1,    0,   0,     1,          1);
const Material Material::lava            (C(FIRE),  0,   1,    0,     1,    0,   0,     1,          1);
const Material Material::leaves          (C(PLANT), 1,   1,    1,     0,    1,   1,     1,          0,  1);
const Material Material::plant           (C(PLANT), 0,   0,    0,     0,    0,   0,     1,          0);
const Material Material::replaceablePlant(C(PLANT), 0,   0,    0,     0,    1,   0,     1,          1);
const Material Material::sponge          (C(CLOTH), 1,   1,    1,     0,    0,   0,     1,          0);
const Material Material::cloth           (C(CLOTH), 1,   1,    1,     0,    1,   0,     1,          0);
const Material Material::fire            (C(NONE),  0,   0,    0,     0,    0,   0,     1,          1);
const Material Material::sand            (C(SAND),  1,   1,    1,     0,    0,   0,     1,          0);
const Material Material::decoration      (C(NONE),  0,   0,    0,     0,    0,   0,     1,          0);
const Material Material::clothDecoration (C(CLOTH), 0,   0,    0,     0,    1,   0,     1,          0);
const Material Material::glass           (C(NONE),  1,   1,    1,     0,    0,   1,     1,          0,  1);

const Material Material::buildable_glass (C(NONE),  1,   1,    1,     0,    0,   0,     1,          0);

const Material Material::piston          (C(STONE), 1,   1,    1,     0,    0,   0,     1,          0);

const Material Material::heavyMetal      (C(METAL), 1,   1,    1,     0,    0,   0,     0,          0);
const Material Material::explosive       (C(FIRE),  1,   1,    1,     0,    1,   1,     1,          0,  1);
const Material Material::ice             (C(ICE),   1,   1,    1,     0,    0,   1,     1,          0,  1);
const Material Material::topSnow         (C(SNOW),  0,   0,    0,     0,    0,   1,     0,          1,  1);
const Material Material::snow            (C(SNOW),  1,   1,    1,     0,    0,   0,     0,          0);
const Material Material::cactus          (C(PLANT), 1,   1,    1,     0,    0,   1,     1,          0,  1);
const Material Material::clay            (C(CLAY),  1,   1,    1,     0,    0,   0,     1,          0);
const Material Material::vegetable       (C(PLANT), 1,   1,    1,     0,    0,   0,     1,          0);
const Material Material::portal          (C(NONE),  0,   0,    0,     0,    0,   0,     1,          0);
const Material Material::cake            (C(NONE),  1,   1,    1,     0,    0,   0,     1,          0);
const Material Material::web             (C(CLOTH), 1,   1,    0,     0,    0,   0,     0,          0);

const Material Material::egg             (C(PLANT), 1,   1,    1,     0,    0,   0,     1,          0);
#undef C
