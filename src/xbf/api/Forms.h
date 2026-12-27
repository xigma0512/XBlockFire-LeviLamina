#pragma once

namespace xbf {

// LeviLamina hooks the answers to forms when it sends its first form, and stops all threads of the server for that:
// 0.04 to 0.15 s. Makes it do so when the first player joins and nobody else is there, not at the first shop.
void prepareForms();

} // namespace xbf
