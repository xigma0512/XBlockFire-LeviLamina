#pragma once

#include <source_location>
#include <string>

// How long the plugin's own work took since the last reset(), and which piece of it took the longest. A piece is a
// scheduled task or a listener of a Signal, named after the line that registered it. On the server thread only.
namespace xbf::work {

using Place = std::source_location;

struct Part {
    Place  place;
    double ms = 0;
};

struct Summary {
    double ms = 0;  // all pieces
    Part   longest; // of those that did not run inside another one
    Part   inner;   // what took the longest inside `longest`; 0 ms when that was `longest` itself
};

void           reset();
Summary const& sinceReset();

// "phase/PhaseManager.cpp:58": there is more than one Action.cpp
std::string name(Place const& place);

// Times its own lifetime.
class Timer {
public:
    explicit Timer(Place place = Place::current());
    ~Timer();
    Timer(Timer const&)            = delete;
    Timer& operator=(Timer const&) = delete;

private:
    Timer* mOuter;
    Place  mPlace;
    double mStart;
    double mInside = 0; // ms of the timers inside this one
    Part   mWorst;      // the longest of those, each without what ran inside it
};

} // namespace xbf::work
