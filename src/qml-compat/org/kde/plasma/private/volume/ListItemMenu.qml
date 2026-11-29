import QtQuick
QtObject {
    enum ItemType { None, Sink, SinkInput, Source, SourceOutput }
    property var pulseObject: null
    property var cardModel: null
    property int itemType: 0
    property var sourceModel: null
    property var visualParent: null
    property int placement: 0
    readonly property bool hasContent: false
    property bool visible: false
    function open(x, y) {}
    function show() {}
}
