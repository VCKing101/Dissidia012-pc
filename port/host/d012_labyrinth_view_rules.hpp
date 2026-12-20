#pragma once

// The moves of the Labyrinth's two added looks (d012_labyrinth_view.cpp,
// docs/port/labyrinth-view.md): the map's room cursor and the held Job
// Cards. No game here, so d012_tests checks them.
//
// MIT licence; see port/README.md.

#include <algorithm>
#include <array>
#include <cstdlib>
#include <vector>

namespace d012::labyrinth_view_rules {

// A room on the map as the game keeps it (work block +0x38A0 +0x26D6C, 8
// bytes each): its cell (x in steps of 4, rows at odd y) and whether the
// player has found it (bit 0 of its flags), which is when the map shows it.
struct Room {
    int x = 0;
    int y = 0;
    bool found = false;
};

// The found room a D-pad press moves to from room `from`, or `from` when
// there is none that way. Rooms that way only (left: smaller x; up: smaller
// y); the nearest along the press, a step across it counting double, so a
// row stays a row and a column a column.
inline int step(const std::vector<Room> &rooms, int from, int dx, int dy) {
    if (from < 0 || from >= static_cast<int>(rooms.size()) || (dx == 0 && dy == 0)) return from;
    const Room &at = rooms[static_cast<std::size_t>(from)];
    int best = from, best_cost = 0, best_across = 0;
    for (int i = 0; i < static_cast<int>(rooms.size()); ++i) {
        const Room &r = rooms[static_cast<std::size_t>(i)];
        if (i == from || !r.found) continue;
        const int along = dx != 0 ? (r.x - at.x) * dx : (r.y - at.y) * dy;
        if (along <= 0) continue;
        const int across = std::abs(dx != 0 ? r.y - at.y : r.x - at.x);
        const int cost = along + 2 * across;
        if (best == from || cost < best_cost || (cost == best_cost && across < best_across)) {
            best = i;
            best_cost = cost;
            best_across = across;
        }
    }
    return best;
}

// The room to start on: the one the player is in (its floor record), when
// it is found; else the first found room. -1 when none is found.
inline int start(const std::vector<Room> &rooms, const std::vector<int> &floors, int player_floor) {
    int first = -1;
    for (int i = 0; i < static_cast<int>(rooms.size()); ++i) {
        if (!rooms[static_cast<std::size_t>(i)].found) continue;
        if (i < static_cast<int>(floors.size()) && floors[static_cast<std::size_t>(i)] == player_floor) return i;
        if (first < 0) first = i;
    }
    return first;
}

// The map shows 40 cells across from its left edge (12 down from its top):
// the edge moved as little as it takes to show a room of 4 cells at `at`
// with a cell to spare on each side, within 0..most.
inline int follow(int edge, int at, int room, int shown, int most) {
    if (at - 1 < edge) edge = at - 1;
    if (at + room + 1 > edge + shown) edge = at + room + 1 - shown;
    return std::clamp(edge, 0, std::max(0, most));
}

// The held Job Cards (work block +0x2E70: three slots, -1 empty). The slot
// left or right of `from` that holds a card, or `from` when none does.
inline int next_card(const std::array<int, 3> &slots, int from, int dir) {
    for (int i = from + dir; i >= 0 && i < 3; i += dir)
        if (slots[static_cast<std::size_t>(i)] >= 0) return i;
    return from;
}

// The first slot holding a card, -1 when none does.
inline int first_card(const std::array<int, 3> &slots) {
    for (int i = 0; i < 3; ++i)
        if (slots[static_cast<std::size_t>(i)] >= 0) return i;
    return -1;
}

}  // namespace d012::labyrinth_view_rules
