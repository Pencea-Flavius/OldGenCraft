#pragma once

class Enchantment;

struct EnchantmentInstance {
    const Enchantment* enchantment;
    int level;
    EnchantmentInstance() : enchantment(0), level(0) {}
    EnchantmentInstance(const Enchantment* e, int level) : enchantment(e), level(level) {}
};
