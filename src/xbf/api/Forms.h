#pragma once

namespace xbf {

// LeviLamina hooks the answers to forms when it sends its first form, and stops all threads of the server for
// that: 0.04 to 0.1 s. Does it now instead of in the middle of a match. Nobody receives anything.
void prepareForms();

} // namespace xbf
