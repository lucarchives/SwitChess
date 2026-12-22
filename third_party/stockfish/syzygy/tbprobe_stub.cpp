// SwitChess, 2026-12-22 : remplace tbprobe.cpp. Les tables de finales Syzygy ne
// sont pas embarquées, le moteur se comporte comme si aucune n'était installée.
#include "tbprobe.h"

namespace Tablebases {

int MaxCardinality = 0;

void init(const std::string&) {}
WDLScore probe_wdl(Position&, ProbeState* result) { *result = FAIL; return WDLDraw; }
int probe_dtz(Position&, ProbeState* result) { *result = FAIL; return 0; }
bool root_probe(Position&, Search::RootMoves&) { return false; }
bool root_probe_wdl(Position&, Search::RootMoves&) { return false; }

}  // namespace Tablebases
