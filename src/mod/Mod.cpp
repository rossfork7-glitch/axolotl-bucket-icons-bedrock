#include "mod/Mod.h"

#include "ll/api/mod/RegisterHelper.h"

#include "mod/Icons.h"

namespace abi {

Mod& Mod::getInstance() {
    static Mod instance;
    return instance;
}

// Hooks go in at load time so the texture atlas build is seen, even if it runs before enable().
bool Mod::load() {
    if (!icons::install()) {
        getSelf().getLogger().error("Couldn't hook the item icon lookup; buckets will look normal");
        return false;
    }
    return true;
}

bool Mod::enable() {
    if (!icons::install()) return false; // re-enabled after a disable
    getSelf().getLogger().info("Ready: axolotl buckets show the variant and age inside");
    return true;
}

bool Mod::disable() {
    icons::uninstall();
    return true;
}

} // namespace abi

LL_REGISTER_MOD(abi::Mod, abi::Mod::getInstance());
