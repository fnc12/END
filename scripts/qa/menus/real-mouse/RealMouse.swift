// Copyright 2026 fnc12. GPL v3 or later (see LICENSE.md).
//
// Real mouse and keyboard input for the window checks of the menus
// (scripts/qa/menus/run-lobby-right-click-checks-macos.sh):
// the events are posted at the HID level, so they go through macOS, SDL and the game's mouse device as a player's click
// does. Only for a machine nobody uses (the gui-sandbox VM): it moves the pointer and clicks wherever it is told.
//
//   real-mouse left|right <x> <y>    a click at that screen point (points, top left origin)
//   real-mouse back|forward <x> <y>  a press of a side button there: macOS's other button 3 (Back, SDL's X1) or 4
//                                    (Forward, SDL's X2), as a mouse with side buttons sends it
//   real-mouse key escape            a press of Esc (down, then up), as a keyboard sends it
//   real-mouse window <owner name>   "x y width height" of that program's largest window on screen
//   real-mouse screen                "width height scale" of the main screen
//   real-mouse fit <width> <height>  switches the main screen to the smallest 1x mode at least that big unless the
//                                    current one is; prints the mode before, "width height scale", to restore
//   real-mouse mode <width> <height> <scale>   switches the main screen to that mode
//
// Build: swiftc -O RealMouse.swift -o real-mouse (Xcode's command line tools).

import AppKit
import CoreGraphics
import Foundation

let arguments = CommandLine.arguments

func fail(_ message: String) -> Never {
    FileHandle.standardError.write((message + "\n").data(using: .utf8)!)
    exit(1)
}

func click(_ button: CGMouseButton, at point: CGPoint) {
    let types: [CGEventType] = button == .left ? [.leftMouseDown, .leftMouseUp] : [.rightMouseDown, .rightMouseUp]
    CGEvent(mouseEventSource: nil, mouseType: .mouseMoved, mouseCursorPosition: point, mouseButton: button)!
        .post(tap: .cghidEventTap)
    usleep(150_000)
    for type in types {
        CGEvent(mouseEventSource: nil, mouseType: type, mouseCursorPosition: point, mouseButton: button)!
            .post(tap: .cghidEventTap)
        usleep(80_000)
    }
}

func pressSideButton(_ buttonNumber: UInt32, at point: CGPoint) {
    let button = CGMouseButton(rawValue: buttonNumber)!
    CGEvent(mouseEventSource: nil, mouseType: .mouseMoved, mouseCursorPosition: point, mouseButton: .left)!
        .post(tap: .cghidEventTap)
    usleep(150_000)
    for type in [CGEventType.otherMouseDown, CGEventType.otherMouseUp] {
        let event = CGEvent(mouseEventSource: nil, mouseType: type, mouseCursorPosition: point, mouseButton: button)!
        event.setIntegerValueField(.mouseEventButtonNumber, value: Int64(buttonNumber))
        event.post(tap: .cghidEventTap)
        usleep(80_000)
    }
}

func pressKey(_ virtualKey: CGKeyCode) {
    for keyDown in [true, false] {
        CGEvent(keyboardEventSource: nil, virtualKey: virtualKey, keyDown: keyDown)!.post(tap: .cghidEventTap)
        usleep(80_000)
    }
}

func displayModes() -> [CGDisplayMode] {
    let options = [kCGDisplayShowDuplicateLowResolutionModes: kCFBooleanTrue] as CFDictionary
    return CGDisplayCopyAllDisplayModes(CGMainDisplayID(), options) as? [CGDisplayMode] ?? []
}

func scale(of mode: CGDisplayMode) -> Int {
    return mode.pixelWidth / max(mode.width, 1)
}

func switchMode(to mode: CGDisplayMode) {
    var configuration: CGDisplayConfigRef?
    CGBeginDisplayConfiguration(&configuration)
    CGConfigureDisplayWithDisplayMode(configuration, CGMainDisplayID(), mode, nil)
    if CGCompleteDisplayConfiguration(configuration, .permanently) != .success {
        fail("the screen mode was not changed")
    }
    usleep(1_500_000)
}

func point(_ index: Int) -> CGPoint {
    guard arguments.count > index + 1, let x = Double(arguments[index]), let y = Double(arguments[index + 1]) else {
        fail("usage: real-mouse left|right|back|forward <x> <y>")
    }
    return CGPoint(x: x, y: y)
}

guard arguments.count >= 2 else {
    fail("usage: real-mouse left|right|back|forward|key|window|screen|fit|mode ...")
}
switch arguments[1] {
case "left":
    click(.left, at: point(2))
case "right":
    click(.right, at: point(2))
case "back":
    pressSideButton(3, at: point(2))
case "forward":
    pressSideButton(4, at: point(2))
case "key":
    guard arguments.count >= 3, arguments[2] == "escape" else {
        fail("usage: real-mouse key escape")
    }
    pressKey(53)  // kVK_Escape
case "window":
    guard arguments.count >= 3 else {
        fail("usage: real-mouse window <owner name>")
    }
    let options: CGWindowListOption = [.optionOnScreenOnly, .excludeDesktopElements]
    let windows = CGWindowListCopyWindowInfo(options, kCGNullWindowID) as? [[String: Any]] ?? []
    var largest: CGRect?
    for window in windows {
        guard let owner = window[kCGWindowOwnerName as String] as? String, owner == arguments[2],
              let boundsDictionary = window[kCGWindowBounds as String] as? NSDictionary,
              let bounds = CGRect(dictionaryRepresentation: boundsDictionary) else {
            continue
        }
        if largest == nil || bounds.width * bounds.height > largest!.width * largest!.height {
            largest = bounds
        }
    }
    guard let bounds = largest else {
        fail("no window of \(arguments[2])")
    }
    print(Int(bounds.minX), Int(bounds.minY), Int(bounds.width), Int(bounds.height))
case "screen":
    let mode = CGDisplayCopyDisplayMode(CGMainDisplayID())!
    print(mode.width, mode.height, scale(of: mode))
case "fit":
    guard arguments.count >= 4, let width = Int(arguments[2]), let height = Int(arguments[3]) else {
        fail("usage: real-mouse fit <width> <height>")
    }
    let current = CGDisplayCopyDisplayMode(CGMainDisplayID())!
    print(current.width, current.height, scale(of: current))
    if scale(of: current) == 1 && current.width >= width && current.height >= height {
        exit(0)
    }
    let fitting = displayModes()
        .filter { scale(of: $0) == 1 && $0.width >= width && $0.height >= height }
        .min { $0.width * $0.height < $1.width * $1.height }
    guard let mode = fitting else {
        fail("no 1x screen mode of at least \(width)x\(height)")
    }
    switchMode(to: mode)
case "mode":
    guard arguments.count >= 5, let width = Int(arguments[2]), let height = Int(arguments[3]),
          let wantedScale = Int(arguments[4]) else {
        fail("usage: real-mouse mode <width> <height> <scale>")
    }
    guard let mode = displayModes().first(where: {
        $0.width == width && $0.height == height && scale(of: $0) == wantedScale
    }) else {
        fail("no screen mode \(width)x\(height) at \(wantedScale)x")
    }
    switchMode(to: mode)
default:
    fail("unknown command \(arguments[1])")
}
