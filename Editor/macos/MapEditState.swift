import Foundation

/// The open map's editing state (map row columns).
struct MapEditState: Equatable {
    var objectRevision: Int64 = -1
    var undoCount = 0
    var redoCount = 0
    var edited = false
    var lastObject: Int64 = 0
    var message = ""
    var savedPath = ""
    var polygonRevision: Int64 = -1  // grows when the polygon triggers (and the water areas) change
    var terrainRevision: Int64 = -1  // grows when the ground changes (a height tool, its undo)
    var atlasRevision: Int64 = -1  // grows when the terrain texture is made again (the map's texture classes changed)
    var saveName = ""  // what Save As offers: "<name> (my edit)" for one of END's official maps (read only)
}
