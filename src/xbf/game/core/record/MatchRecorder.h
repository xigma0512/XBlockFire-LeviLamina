#pragma once

namespace xbf::game::MatchRecorder {

// Writes what happens in a match to data/matches/<time>-<mode>.jsonl, for the balance: scripts/match_summary.py. One JSON
// object per line, written at once, so that the file is good up to the last event when the server crashes. No names: the
// players of a match are p1, p2, ... The fields are described in docs/TECHNICAL.md.
void init();
// Ends the record of a running match: before anything of the match is cleaned up.
void shutdown();

} // namespace xbf::game::MatchRecorder
