#pragma once

#include "xbf/game/ui/form/shop/ShopTypes.h"

#include <vector>

namespace xbf::game {

// ui/form/shop/ShopCatalog.ts
inline constexpr int THROWABLE_TOTAL_LIMIT = 4;

// ShopCategories record (category -> display name).
char const* shopCategoryName(ShopCategoryId category);

// Catalog in the original declaration order.
std::vector<ShopProduct> const& shopCatalog();

namespace ShopCatalogLookup {
ShopProduct const*              getProduct(std::string const& productId); // nullptr when unknown
std::vector<ShopProduct const*> getProductsByCategory(ShopCategoryId category);
ShopProduct const*              getArmorProduct(ArmorTier armorTier);
} // namespace ShopCatalogLookup

} // namespace xbf::game
