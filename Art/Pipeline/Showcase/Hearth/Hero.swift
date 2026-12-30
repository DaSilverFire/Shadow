import AppKit
import ShadowCore

@testable import ShadowMac

@MainActor enum FilmPage {
  static func write(_ image: CGImage, _ url: URL) throws {
    try PhotoLens.png(image)!.write(to: url)
  }
}
@MainActor extension Board {
  func glow(_ p: CGPoint, _ size: Double, _ rgb: Hex, _ a: Double) {
    let g = CGGradient(
      colorsSpace: Self.srgb, colors: [color(rgb, a), color(rgb, 0)] as CFArray, locations: nil)!
    c.drawRadialGradient(
      g, startCenter: p, startRadius: 0, endCenter: p, endRadius: size, options: [])
  }
  func shade(_ start: CGPoint, _ end: CGPoint, _ hue: Hex, _ amount: Double = 1) {
    let g = CGGradient(
      colorsSpace: Self.srgb, colors: [color(hue, amount), color(hue, 0)] as CFArray, locations: nil
    )!
    c.drawLinearGradient(g, start: start, end: end, options: [.drawsBeforeStartLocation])
  }
}
@MainActor final class Hearth {
  let small: Bool
  let w: Int, h: Int, mid: Double, base: Double, scale: Double
  let scene: CGImage, models: [CatModel], engines: [OpaquePointer]
  let studio = CatRenderer.shared!
  let canvas: CatRenderer.Canvas
  func paper() -> Board {
    let b = Board(w, h)
    b.c.scaleBy(x: 1920 / Double(w), y: 1080 / Double(h))
    return b
  }
  init(_ dir: URL, _ compact: Bool) {
    small = compact
    w = compact ? 880 : 1440
    h = compact ? 844 : 560
    mid = compact ? 440 : 1026
    base = compact ? 726 : 448
    scale = compact ? 1.09 : 1
    let room = dir.appendingPathComponent("Art/Rooms/alcove-night.png")
    scene = CGImageSourceCreateImageAtIndex(
      CGImageSourceCreateWithURL(room as CFURL, nil)!, 0, nil)!
    models = ["Shadow", "Biscuit"].map {
      CatModel(url: dir.appendingPathComponent("Assets/Cats/\($0).cat"))!
    }
    engines = [sc_create(111)!, sc_create(333)!]
    canvas = studio.canvas(wide: 1380, high: 1380)!
    for i in 0..<2 { sc_use_model(engines[i], models[i].motionHandle) }
  }
  deinit { for e in engines { sc_destroy(e) } }
  func set() -> CGImage {
    let b = paper()
    let x = mid
    let top = small ? 231.0 : -6
    let width = small ? 1160.0 : 1080
    b.fill(0x201733)
    let bounds = CGRect(x: x - width / 2, y: top, width: width, height: width * 0.625)
    b.layer {
      b.c.clip(to: bounds)
      b.gradient(0x131435, 0x6c65b8, point(x, top + 31), point(x, top + 285))
      let moon = point(x, top + (small ? 150 : 141))
      b.glow(moon, 195, 0xfdbf9f, 0.7)
      b.glow(moon, 83, 0xffcb7b, 0.8)
      b.disc(moon.x, moon.y, 50, 0xffedb7)
      b.layer {
        b.c.addEllipse(in: CGRect(x: moon.x - 50, y: moon.y - 50, width: 100, height: 100))
        b.c.clip()
        b.gradient(0xfffada, 0xffc876, point(x, top + 91), point(x, top + 180))
        for (a, d, r) in [(-28.0, 10.0, 9.0), (-17, 27, 5), (29, -11, 7), (19, -24, 3)] {
          b.disc(x + a, moon.y + d, r, 0xf8c17d, 0.36)
        }
      }
      for j in 0..<45 {
        let px = x + Double((j * 137) % 366) - 183
        let py = top + 49 + Double((j * 47) % 207)
        if hypot(px - x, py - moon.y) > 66 { b.disc(px, py, Double(1 + j % 2), 0xffedd4, 0.76) }
      }
      b.shine(x - 76, top + 125, 11, 0xffefac)
      b.shine(x + 74, top + 109, 8, 0xffefac)
      b.image(scene, bounds)
    }
    if small {
      b.shade(point(440, 238), point(440, 314), 0x201733)
      b.shade(point(440, 0), point(440, 224), 0x352455)
    } else {
      b.shade(point(641, 240), point(850, 240), 0x201733)
      b.shade(point(677, 240), point(763, 240), 0x201733, 0.96)
    }
    b.glow(small ? point(318, 0) : point(245, -15), 582, 0x9a5697, 0.22)
    b.glow(point(x, base + 28), 323, 0xff9a63, 0.21)
    b.shade(point(0, Double(h) + 3), point(0, Double(h) - 89), 0x241534, 0.27)
    for i in [-1.0, 1.0] {
      b.layer {
        b.c.translateBy(x: x + i * 141 * scale, y: base + (i < 0 ? 19 : 5))
        b.c.scaleBy(x: 1.0, y: 0.315)
        b.glow(.zero, 148 * scale, 0x26122f, 0.49)
      }
    }
    let tx = small ? 440.0 : 63
    let ty = small ? 151.0 : 278
    b.label(
      "Shadow", tx, ty, small ? 146 : 174, 0xfff5dd, weight: .heavy, center: small,
      maxWidth: small ? 715 : 603)
    b.label(
      "Pets for your desktop.", tx + (small ? 0 : 7), ty + 69, small ? 49 : 50, 0xffcd80,
      weight: .semibold, center: small)
    for (px, py, r)
      in (small
      ? [(99.0, 100.0, 17.0), (766, 154, 16), (788, 120, 7)]
      : [(93.0, 117.0, 17.0), (128, 94, 7), (592, 132, 17), (630, 113, 8), (508, 431, 11)])
    {
      b.shine(px, py, r, 0xffdc97)
    }
    return b.c.makeImage()!
  }
  func actor(
    _ b: Board, _ index: Int, _ clip: Clip, _ phase: Double, _ yaw: Double, _ x: Double,
    _ y: Double, _ size: Double, _ t: Double
  ) {
    var options = sc_defaults()
    options.size = 108
    let e = engines[index]
    _ = sc_act(e, options, clip.rawValue, phase, SCPoint(), yaw, t + 3)
    var p = SCPortrait()
    sc_portrait(e, &p)
    precondition(
      studio.draw(
        models[index], p, on: canvas, root: point(690, 907.5), pixels: 5.775, outline: true))
    let k = size / 450
    b.image(
      CatRenderer.image(canvas)!,
      CGRect(x: x - 460 * k, y: y - 605 * k, width: 920 * k, height: 920 * k))
  }
  func frame(_ n: Int, _ back: CGImage) -> Board {
    let b = paper()
    let t = Double(n) / 24
    let box = CGRect(x: 0, y: 0, width: w, height: h)
    b.c.addPath(b.path(box, small ? 36 : 46))
    b.c.clip()
    b.image(back, box)
    let tap = 1.25
    let act = (t - tap) / 0.96
    let yaw = 0.35 + 0.20 * kick(t, 0.48, 1.45, 2.2) - 0.12 * ease(t, 2.25, 3.58)
    let wag = -0.43 - 0.10 * kick(t, 0.16, 1.46, 2.54) + 0.13 * ease(t, 2.84, 3.72)
    let peek = kick(t, 1.61, 2.12, 3.22)
    let beat = (t - 1.72) / 1.35
    let dog: Clip = beat >= 0 && beat < 1 ? .listen : .idle
    actor(
      b, 1, dog, dog == .listen ? beat : (t > 3.0 ? 0.38 + (t - 3.0) * 0.09 : 0.25 + 0.13 * t),
      wag - 0.18 * peek, mid + 145 * scale, base - 8, 356 * scale, t)
    actor(
      b, 0, act >= 0 && act < 1 ? .left : .idle, act >= 0 && act < 1 ? act : 0.04 + t * 0.118, yaw,
      mid - 135 * scale, base + 8, 364 * scale, t)
    // The pointer skims the rug, compresses on the touch and settles below the pets.
    let touch = 1.50
    let press = kick(t, touch - 0.07, touch + 0.048, touch + 0.23)
    func path(_ t: Double) -> CGPoint {
      let a = ease(t, 0.12, 0.83)
      let d = ease(t, 0.72, 1.46)
      let bounce = kick(t, touch, touch + 0.31, 2.53)
      let px = -9 - 56 * a + 62 * d + 8 * bounce
      let py = -35 + 70 * a - 74 * d + 61 * bounce
      return point(mid + px * scale, base + py * scale)
    }
    for idx in (1...7).reversed() {
      let delay = Double(idx) * 0.034
      let p = path(t - delay)
      let q = path(t - delay - 0.035)
      let amount = min(1, hypot(p.x - q.x, p.y - q.y) / 6.3) * (1 - delay / 0.28)
      if amount > 0.08 { b.disc(p.x + 6, p.y + 7, amount * 6, 0xffedb0, amount * 0.88) }
    }
    let mouse = path(t)
    let wave = ease(t, touch + 0.02, touch + 0.57)
    if wave > 0 && wave < 1 {
      let bloom = sin(wave * .pi)
      let cx = mid - 2 * scale
      let cy = base - 31 * scale
      b.ring(cx, cy, (16 + 51 * wave) * scale, 3.1, 0xffda8e, 0.66 * (1 - wave))
      for j in [0, 1, 2, 4, 5] {
        let angle = Double(j) * Double.pi / 3 - 0.19 + (j == 4 ? 0.56 : 0)
        let r = (24 + 48 * wave) * scale
        b.shine(
          cx + cos(angle) * r, cy + sin(angle) * r, (j % 2 == 0 ? 14 : 9) * bloom, 0xffed9c,
          angle * 0.18)
      }
    }
    b.glow(mouse, 54 + 26 * press, 0xffcc76, 0.45 + 0.20 * press)
    b.layer {
      b.c.translateBy(x: mouse.x, y: mouse.y)
      let zoom = scale * (1 - 0.25 * press)
      b.c.scaleBy(x: zoom, y: zoom)
      let tip = CGMutablePath()
      tip.move(to: point(0, 0))
      for q in [
        point(9, 53), point(20, 40), point(32, 59), point(43, 52), point(30, 33), point(47, 31),
      ] { tip.addLine(to: q) }
      tip.closeSubpath()
      for (weight, hue) in [(10.0, Hex(0x331932)), (5.0, Hex(0xfffbdf))] {
        b.c.addPath(tip)
        b.c.setLineWidth(weight)
        b.c.setStrokeColor(color(hue))
        b.c.setFillColor(color(0xffbf50))
        b.c.drawPath(using: .fillStroke)
      }
    }
    return b
  }
}
@main @MainActor enum HomeHero {
  static func main() throws {
    let args = CommandLine.arguments
    let src = URL(fileURLWithPath: args[1])
    let dst = URL(fileURLWithPath: args[2])
    for small in [false, true] {
      let room = Hearth(src, small)
      let bg = room.set()
      let name = small ? "Phone" : "Desk"
      for n in 0..<96 {
        try autoreleasepool {
          let b = room.frame(n, bg)
          if args.contains("proof")
            && ![
              0, 9, 19, 27, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 49,
              53, 59, 65, 75, 80, 88, 95,
            ].contains(n)
          {
            return
          }
          try b.save(dst.appendingPathComponent(String(format: "%@-%03d.png", name, n)))
        }
      }
    }
  }
}
