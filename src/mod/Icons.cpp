#include "mod/Icons.h"

#include <array>
#include <atomic>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>

#include "ll/api/memory/Hook.h"
#include "ll/api/service/TargetedBedrock.h"

#include "mc/client/game/ClientInstance.h"
#include "mc/client/gui/screens/controllers/ContainerScreenController.h"
#include "mc/client/gui/controls/renderers/IInventoryItemRendererRenderContext.h"
#include "mc/client/gui/controls/renderers/InventoryItemRenderOwnerData.h"
#include "mc/client/gui/controls/renderers/InventoryItemRenderer.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/client/renderer/game/ItemInHandRenderer.h"
#include "mc/client/renderer/texture/TextureAtlasItem.h"
#include "mc/deps/core/string/HashedString.h"
#include "mc/deps/core/utility/PropertyBag.h"
#include "mc/deps/json/Value.h"
#include "mc/deps/nbt/CompoundTag.h"
#include "mc/deps/nbt/CompoundTagVariant.h"
#include "mc/world/Container.h"
#include "mc/world/actor/player/Inventory.h"
#include "mc/world/item/Item.h"
#include "mc/world/item/ItemIconInfoType.h"
#include "mc/world/item/ItemStack.h"
#include "mc/world/item/ItemStackBase.h"
#include "mc/world/item/ResolvedItemIconInfo.h"

#include "mod/Mod.h"

namespace abi::icons {
namespace {

constexpr std::string_view kBucketName = "minecraft:axolotl_bucket";

// Every icon in the texture pack's item_texture.json starts with this.
constexpr std::string_view kIconPrefix = "abi_axolotl_bucket_";

// Bedrock's axolotl "Variant" numbers, in order.
constexpr std::array<std::string_view, 5> kVariantNames{"lucy", "cyan", "gold", "wild", "blue"};

// What's in a bucket.
struct Contents {
    int  variant = 0;
    bool baby    = false;

    // Adult lucy keeps the game's own icon, so packs that change it still apply.
    [[nodiscard]] bool usesGameIcon() const { return variant == 0 && !baby; }

    // A small number unique to each variant and age.
    [[nodiscard]] int id() const { return variant * 2 + (baby ? 1 : 0); }
};

std::optional<int> readInt(CompoundTag const& tag, std::string_view key) {
    if (!tag.contains(key)) return std::nullopt;
    auto const& value = tag[key];
    if (!value.is_number_integer()) return std::nullopt;
    return static_cast<int>(value);
}

// Bucket data holds the saved axolotl, e.g. Variant:1 and BodyID:"item.axolotlBabyBodySingle.name".
std::optional<Contents> readContents(ItemStackBase const& stack) {
    CompoundTag const* tag = stack.mUserData.get();
    if (!tag) return std::nullopt;

    auto variant = readInt(*tag, "Variant");
    if (!variant || *variant < 0 || *variant >= static_cast<int>(kVariantNames.size())) return std::nullopt;

    Contents contents{*variant, false};
    if (tag->contains("BodyID") && (*tag)["BodyID"].is_string()) {
        contents.baby = static_cast<std::string const&>((*tag)["BodyID"]).find("Baby") != std::string::npos;
    } else if (auto age = readInt(*tag, "Age")) {
        contents.baby = *age < 0;
    }
    return contents;
}

bool isBucket(ItemStackBase const& stack) { return stack.getTypeName() == kBucketName; }

std::string iconName(Contents const& contents) {
    std::string name{kIconPrefix};
    name += kVariantNames[contents.variant];
    if (contents.baby) name += "_baby";
    return name;
}

// ---- texture pack detection -------------------------------------------------------------------

// Set once the game builds an atlas entry from the texture pack. Without the pack the icon
// names don't exist, so buckets keep their normal icon instead of a missing texture.
std::atomic<bool> packLoaded{false};

bool packReady() { return packLoaded.load(std::memory_order_relaxed); }

// The game constructs one TextureAtlasItem per entry in item_texture.json.
LL_TYPE_INSTANCE_HOOK(
    AtlasItemCtorHook,
    ll::memory::HookPriority::Normal,
    ::TextureAtlasItem,
    &::TextureAtlasItem::$ctor,
    void*,
    ::std::string const& name,
    uint64               count,
    bool                 isAdditive
) {
    if (name.starts_with(kIconPrefix)) packLoaded.store(true, std::memory_order_relaxed);
    return origin(name, count, isAdditive);
}

void warnMissingPackOnce() {
    static std::once_flag once;
    std::call_once(once, [] {
        Mod::getInstance().getSelf().getLogger().warn(
            "The Axolotl Bucket Icons texture pack isn't active, so buckets keep their normal icon. "
            "Turn it on in Settings > Global Resources."
        );
    });
}

// ---- the icon swap ----------------------------------------------------------------------------

// Some callers draw from a copy of the stack that has lost its axolotl data (an inventory slot
// is rebuilt from the item id alone). They set this to the real contents while they draw.
thread_local std::optional<Contents> tContents;

class ScopedContents {
public:
    explicit ScopedContents(std::optional<Contents> contents) : mPrevious(tContents) { tContents = contents; }
    ~ScopedContents() { tContents = mPrevious; }

    ScopedContents(ScopedContents const&)            = delete;
    ScopedContents& operator=(ScopedContents const&) = delete;

private:
    std::optional<Contents> mPrevious;
};

// BucketItem doesn't override getIconInfo, so every bucket's icon comes from here.
LL_TYPE_INSTANCE_HOOK(
    GetIconInfoHook,
    ll::memory::HookPriority::Normal,
    ::Item,
    &::Item::$getIconInfo,
    ::ResolvedItemIconInfo,
    ::ItemStackBase const& item,
    int                    newAnimationFrame,
    bool                   inInventoryPane
) {
    auto info = origin(item, newAnimationFrame, inInventoryPane);
    if (this->mFullName->getString() != kBucketName) return info;

    auto contents = readContents(item);
    if (!contents) contents = tContents;
    if (!contents || contents->usesGameIcon()) return info;

    if (!packReady()) {
        warnMissingPackOnce();
        return info;
    }
    info.mIconName  = iconName(*contents);
    info.mIconFrame = 0;
    info.mIconType  = ::ItemIconInfoType::Icon;
    return info;
}

// ---- hotbar and inventory slots ---------------------------------------------------------------

// Each slot is drawn by an InventoryItemRenderer whose stack is rebuilt from the item id, so it
// has no axolotl data. Its UI property bag names the collection and slot it shows. On an open
// inventory or container screen, the screen's controller gives the real stack for that slot;
// the HUD hotbar has no controller, so its slots are read from the player's inventory.
std::atomic<ContainerScreenController*> gScreen{nullptr};

LL_TYPE_INSTANCE_HOOK(
    ScreenTickHook,
    ll::memory::HookPriority::Normal,
    ::ContainerScreenController,
    &::ContainerScreenController::$tick,
    ::ui::DirtyFlag
) {
    gScreen.store(this, std::memory_order_relaxed);
    return origin();
}

LL_TYPE_INSTANCE_HOOK(
    ScreenLeaveHook,
    ll::memory::HookPriority::Normal,
    ::ContainerScreenController,
    &::ContainerScreenController::$onLeave,
    void
) {
    ContainerScreenController* self = this;
    gScreen.compare_exchange_strong(self, nullptr, std::memory_order_relaxed);
    origin();
}

LL_TYPE_INSTANCE_HOOK(
    ScreenDtorHook,
    ll::memory::HookPriority::Normal,
    ::ContainerScreenController,
    &::ContainerScreenController::$dtor,
    void
) {
    ContainerScreenController* self = this;
    gScreen.compare_exchange_strong(self, nullptr, std::memory_order_relaxed);
    origin();
}

std::optional<Contents> slotContents(PropertyBag const& propertyBag) {
    Json::Value const& bag = propertyBag.mJsonValue;
    if (!bag.isMember("#collection_name") || !bag.isMember("#collection_index")) return std::nullopt;

    std::string collection = bag["#collection_name"].asString("");
    int         index      = bag["#collection_index"].asInt(-1);
    if (index < 0) return std::nullopt;

    if (auto* screen = gScreen.load(std::memory_order_relaxed)) {
        ItemStack const& stack = screen->_getItemStack(collection, index);
        if (isBucket(stack)) return readContents(stack);
    }

    // The HUD hotbar: its indices are inventory slots.
    if (collection != "hotbar_items") return std::nullopt;
    auto client = ll::service::getClientInstance();
    if (!client) return std::nullopt;
    auto* player = client->getLocalPlayer();
    if (!player) return std::nullopt;

    auto& inventory = player->getInventory();
    if (index >= inventory.getContainerSize()) return std::nullopt;

    ItemStack const& stack = inventory.getItem(index);
    if (!isBucket(stack)) return std::nullopt; // the slot and the drawn item must agree
    return readContents(stack);
}

LL_TYPE_INSTANCE_HOOK(
    InventoryRenderHook,
    ll::memory::HookPriority::Normal,
    ::InventoryItemRenderer,
    &::InventoryItemRenderer::_render,
    void,
    ::IInventoryItemRendererRenderContext& renderContext,
    ::InventoryItemRenderOwnerData const&  owner,
    int                                    pass
) {
    std::optional<Contents> contents;
    if (packReady() && isBucket(this->mItemInstance)) contents = slotContents(owner.mPropertyBag);

    ScopedContents scope(contents);
    origin(renderContext, owner, pass);
}

// ---- held item --------------------------------------------------------------------------------

// The held item's model is built once and cached by item id and aux value, so every axolotl
// bucket would reuse the first one drawn. Drawing a copy with an aux value unique to the
// variant gives each its own model. Only the throwaway copy changes, never the real item.
constexpr short kHeldAuxBase = 1000;

LL_TYPE_INSTANCE_HOOK(
    HeldItemRenderHook,
    ll::memory::HookPriority::Normal,
    ::ItemInHandRenderer,
    &::ItemInHandRenderer::renderItem,
    void,
    ::BaseActorRenderContext& renderContext,
    ::Actor&                  entity,
    ::ItemStack const&        item,
    bool                      posAndRotSetByJSON,
    ::ItemContextFlags        itemFlags,
    bool                      useMatrixAsIs,
    bool                      renderingMainHand
) {
    std::optional<Contents> contents;
    if (packReady() && isBucket(item)) contents = readContents(item);
    if (!contents || contents->usesGameIcon()) {
        origin(renderContext, entity, item, posAndRotSetByJSON, itemFlags, useMatrixAsIs, renderingMainHand);
        return;
    }

    ItemStack copy(item);
    copy.mAuxValue = static_cast<short>(kHeldAuxBase + contents->id());

    ScopedContents scope(contents);
    origin(renderContext, entity, copy, posAndRotSetByJSON, itemFlags, useMatrixAsIs, renderingMainHand);
}

bool hooked = false;

} // namespace

bool install() {
    if (hooked) return true;
    if (AtlasItemCtorHook::hook() != 0) return false;
    if (GetIconInfoHook::hook() != 0) {
        AtlasItemCtorHook::unhook();
        return false;
    }

    // Without these the icon still changes wherever the stack carries its own data.
    auto& logger = Mod::getInstance().getSelf().getLogger();
    if (InventoryRenderHook::hook() != 0) logger.warn("Couldn't hook inventory slots; they keep the normal icon");
    if (ScreenDtorHook::hook() != 0 || ScreenTickHook::hook() != 0 || ScreenLeaveHook::hook() != 0) {
        logger.warn("Couldn't hook inventory screens; only the hotbar shows the right axolotl");
    }
    if (HeldItemRenderHook::hook() != 0) logger.warn("Couldn't hook the held item; it may show the wrong axolotl");

    hooked = true;
    return true;
}

void uninstall() {
    if (!hooked) return;
    HeldItemRenderHook::unhook();
    ScreenLeaveHook::unhook();
    ScreenTickHook::unhook();
    ScreenDtorHook::unhook();
    gScreen.store(nullptr);
    InventoryRenderHook::unhook();
    GetIconInfoHook::unhook();
    AtlasItemCtorHook::unhook();
    hooked = false;
}

} // namespace abi::icons
