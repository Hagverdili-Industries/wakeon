pragma Singleton
import QtQuick

QtObject {
    id: theme

    property bool darkMode: true

    // Backgrounds
    readonly property color bgWindow:          darkMode ? "#0B1120" : "#F1F5F9"
    readonly property color bgHeader:          darkMode ? "#0F172A" : "#FFFFFF"
    readonly property color bgSurface:         darkMode ? "#131C2E" : "#FFFFFF"
    readonly property color bgSurfaceElevated: darkMode ? "#19253C" : "#F8FAFC"
    readonly property color bgSurfaceHover:    darkMode ? "#1E2D49" : "#F1F5F9"
    readonly property color bgInput:           darkMode ? "#0D1526" : "#F8FAFC"
    readonly property color bgChip:            darkMode ? "#1A2740" : "#EEF2F6"
    readonly property color bgOverlay:         darkMode ? "#A6040812" : "#660F172A"

    // Borders
    readonly property color borderSubtle:      darkMode ? "#22324F" : "#E2E8F0"
    readonly property color borderStrong:      darkMode ? "#31466B" : "#CBD5E1"
    readonly property color borderFocus:       darkMode ? "#38BDF8" : "#0284C7"

    // Typography
    readonly property color textPrimary:       darkMode ? "#F8FAFC" : "#0F172A"
    readonly property color textSecondary:     darkMode ? "#94A3B8" : "#475569"
    readonly property color textMuted:         darkMode ? "#64748B" : "#94A3B8"
    readonly property color textOnAccent:      "#FFFFFF"

    // Brand & Semantic Status Colors
    readonly property color accent:            darkMode ? "#0EA5E9" : "#0284C7"
    readonly property color accentHover:       darkMode ? "#38BDF8" : "#0369A1"
    readonly property color accentSoft:        darkMode ? "#2438BDF8" : "#1A0284C7"

    readonly property color online:            darkMode ? "#10B981" : "#059669"
    readonly property color onlineSoft:        darkMode ? "#2410B981" : "#1A059669"

    readonly property color waking:            darkMode ? "#F59E0B" : "#D97706"
    readonly property color wakingSoft:        darkMode ? "#26F59E0B" : "#1AD97706"

    readonly property color offline:           darkMode ? "#F43F5E" : "#E11D48"
    readonly property color offlineSoft:       darkMode ? "#22F43F5E" : "#16E11D48"

    readonly property color checking:          darkMode ? "#38BDF8" : "#0284C7"
    readonly property color checkingSoft:      darkMode ? "#2438BDF8" : "#180284C7"

    readonly property color favorite:          "#FBBF24"
    readonly property color danger:            darkMode ? "#EF4444" : "#DC2626"
    readonly property color dangerSoft:        darkMode ? "#26EF4444" : "#18DC2626"

    // Metrics & Fonts
    readonly property int radiusSm: 8
    readonly property int radiusMd: 12
    readonly property int radiusLg: 16

    readonly property string monoFont: Qt.platform.os === "windows" ? "Consolas" : "Monospace"
}
