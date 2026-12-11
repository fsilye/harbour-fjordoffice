// Copyright (c) 2026 Frank Paul Silye
// SPDX-License-Identifier: AGPL-3.0-only

// The app's own documents, to try it with.
import QtQuick 2.6
import Sailfish.Silica 1.0
import "../components"

Page {
    readonly property string samplesDir: "/usr/share/harbour-fjordoffice/samples/"
    readonly property var titles: ({
        "sample.docx": qsTr("Text document"),
        "long.docx": qsTr("Long text document"),
        "sample.xlsx": qsTr("Spreadsheet"),
        "large.xlsx": qsTr("Large spreadsheet"),
        "sample.pptx": qsTr("Presentation"),
        "sample.pdf": qsTr("PDF"),
        "contents.pdf": qsTr("PDF with contents and links"),
        "contents.xps": qsTr("XPS with contents and links"),
        "contents.djvu": qsTr("DjVu with contents and links"),
        "semicolon.csv": qsTr("CSV with semicolons"),
        "cyrillic.txt": qsTr("Text in another encoding"),
        "damaged.docx": qsTr("Damaged document"),
        "password.docx": qsTr("Document with the password “%1”").arg("fjord"),
        "password.pdf": qsTr("PDF with the password “%1”").arg("fjord"),
        "endless.ods": qsTr("Spreadsheet that never finishes opening"),
        "memory.odt": qsTr("Document that fills the memory")
    })

    allowedOrientations: Orientation.All

    ListModel {
        id: samples

        ListElement { file: "sample.docx"; kind: "text"; difficult: false }
        ListElement { file: "long.docx"; kind: "text"; difficult: false }
        ListElement { file: "sample.xlsx"; kind: "spreadsheet"; difficult: false }
        ListElement { file: "large.xlsx"; kind: "spreadsheet"; difficult: false }
        ListElement { file: "sample.pptx"; kind: "presentation"; difficult: false }
        ListElement { file: "sample.pdf"; kind: "pdf"; difficult: false }
        ListElement { file: "contents.pdf"; kind: "pdf"; difficult: false }
        ListElement { file: "contents.xps"; kind: "pages"; difficult: false }
        ListElement { file: "contents.djvu"; kind: "pages"; difficult: false }
        ListElement { file: "semicolon.csv"; kind: "spreadsheet"; difficult: false }
        ListElement { file: "cyrillic.txt"; kind: "text"; difficult: false }
        ListElement { file: "damaged.docx"; kind: "text"; difficult: true }
        ListElement { file: "password.docx"; kind: "text"; difficult: true }
        ListElement { file: "password.pdf"; kind: "pdf"; difficult: true }
        ListElement { file: "endless.ods"; kind: "spreadsheet"; difficult: true }
        ListElement { file: "memory.odt"; kind: "text"; difficult: true }
    }

    SilicaListView {
        anchors.fill: parent
        model: samples

        header: PageHeader {
            title: qsTr("Samples")
        }

        section {
            property: "difficult"
            delegate: SectionHeader {
                text: section === "true" ? qsTr("Difficult files") : qsTr("Documents")
            }
        }

        delegate: DocumentItem {
            kind: model.kind
            title: titles[model.file]
            description: model.file
            onClicked: pageStack.push(Qt.resolvedUrl("DocumentPage.qml"), { path: samplesDir + model.file, listed: false })
        }

        VerticalScrollDecorator {}
    }
}
