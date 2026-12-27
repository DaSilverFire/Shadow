import AppKit
import ShadowCore
import SwiftUI

@testable import ShadowMac

/// Close-ups of live Play layers. This uses the real lure, staging bounds,
/// paw reactions and artwork without opening a window on the desktop.
@MainActor final class PlayroomTake {
  static let size = CGSize(width: 752, height: 423)
  let actors: Players
  let actor: PointerTake
  let props = PlayProps(frame: CGRect(origin: .zero, size: size))
  let toys = Toys()
  let rounds = PlayRounds()
  let bg: CGImage
  let height = Double(size.height)
  let night: Bool
  var answer: Int = -1
  var ready = 0
  var picked = 0
  var pointer = point(448, 293)
  var answerPoint = point(0, 0)
  var previous = point(443, 298)
  var mousePoses = Set<ObjectIdentifier>()
  var times = [Int]()
  init(_ actors: Players, night: Bool) {
    self.actors = actors
    self.night = night
    let model = actors.pet(night ? "Biscuit" : "Shadow")
    actor = PointerTake(
      model, point(night ? 469 : 442, night ? 244 : 279), width: Self.size.width, height: height)
    props.fit(model)
    props.setArea(Self.size, reset: true)
    props.isHidden = true
    toys.family = model.movement
    toys.setArea(Self.size)
    rounds.resize(Self.size)
    let pic = ImageRenderer(
      content: PlayScenery(scene: .sunroom, night: night).frame(
        width: Self.size.width, height: Self.size.height))
    pic.scale = night ? 4 : 6
    bg = pic.cgImage!
    if !night {
      rounds.action(.place(.box, point(572, 97)), props: props, toys: toys, pointer: .zero)
    } else {
      // Every take starts with the left clue. Let the live round pick
      // the next one, and read only the fixture's own visible toy.
      var found = false
      for _ in 0..<64 {
        rounds.action(.start(.find), props: props, toys: toys, pointer: .zero)
        _ = rounds.tick(1 / 60, frame: actor.output, pointer: .zero, props: props, toys: toys)
        if let layer = rounds.cover.layer?.sublayers?.first(where: {
          $0.opacity > 0.01 && $0.bounds.size.width == 72
        }), layer.position.x < Self.size.width * 0.32 {
          found = true
          break
        }
      }
      precondition(found)
    }
  }
  func flip(_ p: CGPoint) -> CGPoint { point(p.x, height - p.y) }
  func advance(_ i: Int) {
    let t = Double(i) / 60
    actor.tick = i
    if i == 116 && !night {
      rounds.action(.place(.mouse, point(181, 102)), props: props, toys: toys, pointer: .zero)
    }
    var pressed = false
    if night {
      if let layer = rounds.cover.layer?.sublayers?.first(where: {
        $0.opacity > 0.95 && !$0.isHidden && $0.bounds.size.width == 72
      }) {
        let index = (0..<3).min {
          abs(rounds.boxCenter($0).x - layer.position.x)
            < abs(rounds.boxCenter($1).x - layer.position.x)
        }!
        if answer != index {
          previous = pointer
          answer = index
          answerPoint = flip(rounds.boxCenter(index))
        }
        mousePoses.insert(ObjectIdentifier(layer.contents as AnyObject))
      }
      if rounds.round?.picking == true {
        ready += 1
        let reach = ease(Double(ready), 0, 26)
        pointer = move(previous, answerPoint, reach, arc: 23)
        if ready == 27 {
          let location = flip(answerPoint)
          let press = NSEvent.mouseEvent(
            with: .leftMouseDown, location: location, modifierFlags: [], timestamp: actor.input.now,
            windowNumber: 0, context: nil, eventNumber: 0, clickCount: 1, pressure: 1)!
          _ = rounds.handle(press, at: location)
          precondition(rounds.round?.found == true)
          picked += 1
          times.append(i)
          ready = 0
          pressed = true
        }
      } else if let latest = times.last, i - latest < 55 {
        pointer = move(answerPoint, point(427, 347), ease(Double(i - latest), 3, 39), arc: -10)
      } else if times.isEmpty {
        pointer = point(461, 342)
        previous = pointer
      }
    } else {
      pointer = move(point(444, 287), point(196, 318), ease(t, 1.42, 1.93), arc: 25)
      pointer = move(pointer, point(431, 352), ease(t, 1.98, 2.68), arc: -18)
    }
    actor.input.screen.height = rounds.petHeight(height, elapsed: 1 / 60)
    actor.step(pointer, down: pressed, press: pressed ? 1 : 0)
    _ = toys.animate(actor.output, now: actor.input.now, elapsed: 1 / 60)
    let live = rounds.tick(
      1 / 60, frame: actor.output, pointer: flip(pointer), props: props, toys: toys)
    sc_lure(actor.engine, live ?? SCLure())
    if !night,
      let l = rounds.floor.layer?.sublayers?.first(where: {
        $0.bounds.size.width == 72 && !$0.isHidden
      })
    {
      mousePoses.insert(ObjectIdentifier(l.contents as AnyObject))
    }
  }
  func paint(_ b: Board, _ i: Int) {
    let t = Double(i) / 60
    var width = 752.0
    var center = point(376, 211.5)
    if !night {
      let reveal = ease(t, 0.54, 2.25)
      let detail = kick(t, 2.3, 4.38, 6.18)
      width = mix(191, 752, reveal) - 253 * detail
      center = move(point(379.75, 100), point(376, 211.5), reveal)
      center = move(center, point(387, 274), detail)
    } else {
      let z = kick(t, 1.24, 1.93, 3.00)
      width = 752 - 304 * z
      center = move(center, point(262, 260), z)
    }
    let mag = 1920 / width
    b.layer {
      b.c.translateBy(x: 960, y: 540)
      b.c.scaleBy(x: mag, y: mag)
      b.c.translateBy(x: -center.x, y: -center.y)
      b.image(bg, CGRect(origin: .zero, size: Self.size))
      @MainActor func paintLayer(_ v: ToyLayer) {
        for l in v.layer?.sublayers ?? [] where !l.isHidden && l.opacity > 0 {
          guard let contents = l.contents, CFGetTypeID(contents as CFTypeRef) == CGImage.typeID
          else { continue }
          b.layer(Double(l.opacity)) {
            b.c.translateBy(x: l.position.x, y: height - l.position.y)
            b.c.scaleBy(x: 1, y: -1)
            b.c.concatenate(l.affineTransform())
            b.c.draw(
              contents as! CGImage,
              in: CGRect(
                x: -l.anchorPoint.x * l.bounds.width, y: -l.anchorPoint.y * l.bounds.height,
                width: l.bounds.width, height: l.bounds.height))
          }
        }
      }
      paintLayer(rounds.floor)
      paintLayer(toys.floor)
      actor.draw(b, actors)
      paintLayer(toys.cover)
      paintLayer(rounds.cover)
      if night || t > 1.34 {
        let pulse =
          night
          ? times.last.map { kick(Double(i - $0), -0.1, 2, 15) } ?? 0 : kick(t, 1.89, 1.94, 2.18)
        b.layer(night ? 1 : ease(t, 1.34, 1.74)) { b.cursor(pointer, 6, pulse) }
      }
    }
  }
}

@MainActor enum Playroom {
  static func export(_ out: URL, proof still: Bool) throws {
    try FileManager.default.createDirectory(at: out, withIntermediateDirectories: true)
    let cast = Players(out)
    let b = Board(still ? 960 : 1280, still ? 540 : 720)
    let day = PlayroomTake(cast, night: false)
    let moon = PlayroomTake(cast, night: true)
    let start = 375
    let frames = [
      0, 56, 87, 104, 121, 147, 175, 196, 222, 254, 278, 314, 346, 370, 380, 394, 416, 442, 467,
      483, 504, 527, 553, 586, 611, 646, 662, 681, 706, 719,
    ]
    for i in 0..<720 {
      try autoreleasepool {
        let j = i - start
        if j < 13 { day.advance(i) }
        if j >= 0 { moon.advance(j) }
        if still && !frames.contains(i) { return }
        if j < 13 { day.paint(b, i) }
        if j >= 0 {
          if j < 13 {
            let previous = b.c.makeImage()!
            moon.paint(b, j)
            b.layer(fade(Double(j), 0, 13)) { b.image(previous, b.full) }
          } else {
            moon.paint(b, j)
          }
        }
        let close = ease(Double(i), 699, 720)
        if close > 0 { b.box(b.full, 0, 0x262239, close) }
        if still {
          try b.save(out.appendingPathComponent(String(format: "Frame-%03d.png", i)))
        } else {
          try FileHandle.standardOutput.write(contentsOf: b.buffer())
        }
      }
    }
    let summary =
      "Distinct mouse poses \(day.mousePoses.count) picked \(moon.picked) clues at \(moon.times.map{$0+start})"
    try summary.write(
      to: out.appendingPathComponent("playroom.txt"), atomically: true, encoding: .utf8)
    precondition(day.mousePoses.count == 12 && moon.picked == 2)
  }
}
