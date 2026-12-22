#pragma once

#include "xbf/game/ui/form/shop/ShopTypes.h"

#include <vector>

namespace xbf::game {

inline constexpr int THROWABLE_TOTAL_LIMIT = 4;

std::vector<ShopProduct> const& shopCatalog();

namespace ShopCatalogLookup {
ShopProduct const*              getProduct(std::string const& productId); // nullptr when unknown
std::vector<ShopProduct const*> getProductsByCategory(ShopCategoryId category);
ShopProduct const*              getArmorProduct(ArmorTier armorTier);
} // namespace ShopCatalogLookup

} // namespace xbf::game
