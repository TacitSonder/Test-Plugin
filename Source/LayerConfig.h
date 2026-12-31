#pragma once

// The plugin has kTabs tabs with kCellsPerTab sample cells each. Every cell is a complete layer
// (bank of samples, speed, level, delay). Cells are numbered tab * kCellsPerTab + cell.
namespace layercfg
{
    constexpr int kTabs = 4;
    constexpr int kCellsPerTab = 4;
    constexpr int kCount = kTabs * kCellsPerTab;             // number of cells
    constexpr int kTailTab = kTabs - 1;                      // the tab that can fire on release
    inline constexpr const char* kTabNames[kTabs] = { "ONSET", "BODY", "EXTRA", "TAIL" };

    constexpr int tabOf (int index) noexcept   { return index / kCellsPerTab; }
    constexpr int cellOf (int index) noexcept  { return index % kCellsPerTab; }
}
