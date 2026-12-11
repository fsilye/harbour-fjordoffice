// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

/*!
    TextFormats - what the text format pages offer: font sizes and colours.

    Properties:
        sizes (list) - font sizes, in points
        colors (list) - text colours, "RRGGBB": those of the word processors' standard palette
        highlights (list) - highlight colours, "RRGGBB": those Word documents can have

    Functions: sizeText(real points) - as the locale writes it; "" for none
*/
pragma Singleton
import QtQuick 2.6

QtObject {
    readonly property var sizes: [8, 9, 10, 10.5, 11, 12, 14, 16, 18, 20, 22, 24, 26, 28, 36, 48, 72]
    readonly property var colors: ["000000", "7F7F7F", "C00000", "FF0000", "FFC000", "FFFF00",
                                   "92D050", "00B050", "00B0F0", "0070C0", "002060", "7030A0"]
    readonly property var highlights: ["FFFF00", "00FF00", "00FFFF", "FF00FF", "0000FF", "FF0000",
                                       "000080", "008080", "008000", "800080", "800000", "808000",
                                       "808080", "C0C0C0", "000000"]

    function sizeText(points) {
        return points > 0 ? Number(points).toLocaleString(Qt.locale(), "f", points % 1 ? 1 : 0) : ""
    }
}
