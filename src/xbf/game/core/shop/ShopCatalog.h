#pragma once

#include "xbf/game/core/shop/ShopTypes.h"

#include <vector>

namespace xbf::game {

inline constexpr int THROWABLE_TOTAL_LIMIT = 4;

std::vector<ShopProduct> const& shopCatalog();

namespace ShopCatalogLookup {
ShopProduct const*              getProduct(std::string const& productId); // nullptr when unknown
ShopProduct const*              getThrowable(std::string const& itemTypeId); // nullptr when it is none
std::vector<ShopProduct const*> getProductsByCategory(ShopCategoryId category);
ShopProduct const*              getArmorProduct(ArmorTier armorTier);
} // namespace ShopCatalogLookup

} // namespace xbf::game
