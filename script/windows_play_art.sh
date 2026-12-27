#!/usr/bin/env bash
# Repaint the Windows Play assets from the same Core Graphics paths as
# the Mac. This is a development tool. The Windows build uses the PNGs.
set -euo pipefail
cd "$(dirname "$0")/.."
src="${SHADOW_PLAY_SOURCE:-Sources/ShadowMac}"
out="${1:-Windows/Art}"
tmp="$(mktemp -d "${TMPDIR:-/tmp}/shadow-play.XXXXXX")"
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$out"
{
  echo 'import AppKit'
  echo 'import ImageIO'
  sed -n '/^enum PlayScene:/,/^}/p; /^private struct PlayPainter/,$p' "$src/PlayScenery.swift"
  echo 'enum ToyArt {'
  sed -n '/^    struct Picture {/,/^    static let density/p; /^    static func picture(/,/^    }$/p' "$src/Toys.swift"
  sed -n '/^    private static func pigment(/,$p' "$src/ToyShelf.swift"
  cat <<'SWIFT'
func save(_ image: CGImage, _ name: String) {
    let url = URL(fileURLWithPath: CommandLine.arguments[1]).appendingPathComponent(name+".png")
    let output = CGImageDestinationCreateWithURL(url as CFURL,"public.png" as CFString,1,nil)!
    CGImageDestinationAddImage(output, image, nil)
    precondition(CGImageDestinationFinalize(output))
    print(name,image.width,image.height)
}
for (key, width, height, factor) in [("Compact",380,402,3), ("Regular",704,448,2), ("Wide",944,448,2), ("Long",1360,448,2)] {
    for scene in PlayScene.allCases {
        for night in [false,true] {
            let w = Double(width), h = Double(height)
            let c = CGContext(data:nil,width:width*factor,height:height*factor,bitsPerComponent:8,bytesPerRow:0,
                              space:CGColorSpace(name:CGColorSpace.sRGB)!,bitmapInfo:CGImageAlphaInfo.noneSkipLast.rawValue)!
            let scale = min(h/448, max(0.68, w/495))
            c.translateBy(x: 0, y: h * Double(factor))
            c.scaleBy(x: scale * Double(factor),y: -scale * Double(factor))
            PlayPainter(c:c,w:w/scale,h:h/scale,night:night).draw(scene)
            save(c.makeImage()!, "Play-\(scene.rawValue)-\(key)-\(night ? "Night" : "Day")")
        }
    }
}
for (name,image) in [("Bubble",ToyArt.soap), ("Mouse",ToyArt.clockwork),
                     ("Feather",ToyArt.plume), ("Spark",ToyArt.twinkle), ("Target",ToyArt.target)] {
    save(image.image,"Play-\(name)")
}
SWIFT
} > "$tmp/main.swift"
xcrun swiftc "$tmp/main.swift" -o "$tmp/draw"
"$tmp/draw" "$out"
