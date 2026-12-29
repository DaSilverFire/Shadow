import SwiftUI

/// The same landscape can fill Play or sit behind the mullions in the studio.
extension RoomPainter {
    func glow(_ x: Double, _ y: Double, _ radius: Double, _ n: Int, _ opacity: Double) {
        let g = CGGradient(
            colorsSpace: CGColorSpace(name: CGColorSpace.sRGB)!,
            colors: [color(n, opacity), color(n, 0)] as CFArray, locations: [0, 1])!
        let p = CGPoint(x: x, y: y)
        c.drawRadialGradient(
            g, startCenter: p, startRadius: 0, endCenter: p, endRadius: radius, options: [])
    }


    func hearthLandscape(_ kind: PlayScene, throughWindow: Bool = false) {
        let snow = kind == .alpine
        let line = h * 0.49
        wash(0,line+12,tone(snow ? 0x77bef1:0xffc485, snow ? 0x212957:0x212349),
             tone(snow ? 0xffeacf:0xffe9c4, snow ? 0x9584bd:0x946199))
        stars(w,12,line-20)
        let sx = w * (snow ? 0.31:0.67)
        glow(sx,line-86,91,0xffdf87,0.4)
        skyLight(sx,line-86,23)
        cloud(w*0.16,line-105,0.84)
        cloud(w*0.8,line-61,0.61)
        if snow {
            alpine(line)
        } else {
            pond(line)
        }
        if !throughWindow { frameLandscape(snow, line) }
    }

    private func fir(_ x: Double, _ y: Double, _ scale: Double, distant: Bool = false) {
        let blue = distant ? tone(0x6198ad,0x4c507b) : tone(0x34728a,0x2a325d)
        let ice = tone(0xe6faff,0x91a6cf)
        at(x,y,scale) {
            rect(-3,-38,6,38,2,tone(0x6f4d52,0x291d38))
            for tier in 0...2 {
                let q = 31.0 - 6.5*Double(tier)
                let v = -13 - 23.0*Double(tier)
                fill([-q,v, 0,v-48, q,v,q*0.2,v+4],blue)
                fill([-q+3,v-5,0,v-48,q-4,v-6,q*0.32,v-14,3,v-9,-q*0.42,v-15],ice)
            }
        }
    }

    private func alpine(_ y: Double) {
        for i in -1...Int(w/140)+1 {
            let x = Double(i)*140+56
            let top = y-93-Double((i+4)*31%50)
            let ice = tone(0xfffaf1,0xd2caeb)
            fill([x-150,y,x,top,x+159,y],tone(0x98b7d3,0x6f709d))
            fill([x+159,y,x,top,x+15,top+65,x-11,y],tone(0x719ec9,0x555985))
            fill([x-53,top+(y-top)*0.352,x,top,x+54,top+(y-top)*0.34,
                  x+20,top+30,x+12,top+40,x-7,top+27,x-29,top+45],ice)
        }
        for i in 0...Int(w/23)+1 {
            fir(Double(i)*23,y+4,0.38 + 0.24*abs(sin(Double(i)*2.3)),distant:true)
        }
        wash(y-4,h,tone(0xb7daef,0x646c98),tone(0xf6fbff,0xb0bbdc))
        oval(w*0.53,y+32,w*0.71,50,tone(0xe6f7fb,0x8893bd))
        for i in 0...6 {
            fir(w-Double(i)*21-7,y+20,0.75+0.28*sin(Double(i)*1.8))
        }
        // A warm A-frame cabin with a log porch, chimney and woodpile.
        at(w*0.75,y+19,min(1.12,w/520)) {
            let wood = tone(0xc8744a,0x824759)
            let rim = tone(0x84463a,0x392540)
            let roof = tone(0xe6f6ff,0xa9b3de)
            oval(3,4,95,12,0x222c54,0.19)
            rect(24,-104,15,59,2,rim)
            rect(20,-107,23,8,3,roof)
            for i in 0..<4 {
                let u=Double(i)
                oval(31+6*sin(2*u),-116-12*u,7+u*3,6+u*3,0xfff9f1,0.45-u*0.08)
            }
            fill([-63,0,-63,-46,-29,-93,64,-50,64,0],wood)
            for n in 1...6 { rect(-62,-7*Double(n),126,1,0,rim,0.39) }
            fill([-30,-95,36,-95,80,-41,10,-41],rim)
            fill([-30,-97,36,-97,80,-45,10,-45],roof)
            stroke([-73,-45,-29,-98,14,-46,79,-46],rim,8)
            stroke([-73,-50,-29,-103,14,-51,79,-51],roof,8)
            rect(-46,-40,32,40,4,rim)
            rect(-42,-35,24,31,3,tone(0x598492,0x465478))
            oval(-22,-17,2,2,0xffdf78)
            for (x,v) in [(-29.0,-64.0),(32.0,-25.0)] {
                let k = x<0 ? 9.0:14.0
                rect(x-k-3,v-12,2*k+6,24,2,rim)
                rect(x-k,v-10,2*k,19,2,0xffcf6c)
                glow(x,v,39,0xffac49,night ? 0.51:0.16)
                stroke([x-k,v,x+k,v],rim,2)
                stroke([x,v-10,x,v+10],rim,2)
            }
            rect(-62,-3,128,6,3,roof)
            rect(-54,-1,49,5,2,rim)
            for j in 0...2 {
                let xx = 64.0+Double(j%2)*12+Double(j/2)*6
                let yy = -2.0-Double(j/2)*11
                oval(xx,yy,7,7,rim)
                oval(xx,yy,5,5,0xefd4a6)
                oval(xx,yy,2,2,wood)
            }
        }
        for i in 0...Int(w/8) {
            let x = (Double(i)*79.3).truncatingRemainder(dividingBy:w)
            let z = (Double(i)*117.21).truncatingRemainder(dividingBy:y+20)
            oval(x,z,1.6,1.6,0xffffff,0.63)
        }
        for i in 0...9 {
            let x = (Double(i)*109.0+20).truncatingRemainder(dividingBy:w)
            spark(x,y+58+Double(i*37%111),i%3==0 ? 5:3,0xffffff,0.65)
        }
    }

    private func pond(_ y: Double) {
        let leaf=tone(0x5a956f,0x266063)
        for j in 0...1 {
            for i in -1...Int(w/86)+1 {
                let n=Double(i)
                let x=n*86 + Double(j)*55
                let v=y+17+Double(j)*23-12*cos(n*2.4)
                oval(x,v,106,90,tone(j==0 ? 0x8fbd84:0x598c71,j==0 ? 0x655284:0x344e69))
            }
        }
        for i in 0...Int(w/36) {
            let x=Double(i)*36
            let v=y-21-9*sin(Double(i)*2.1)
            rect(x-4,v-15,8,y-v+16,1,tone(0x814f39,0x31314c))
            oval(x,v-27,31,26,leaf)
            oval(x-10,v-39,22,16,tone(0x82ae65,0x395a66))
        }
        wash(y-4,h,tone(0x5daeb0,0x304f72),tone(0xb1e2c3,0x346a7e))
        for i in 0...Int(w/8) {
            let x=(Double(i)*97.23).truncatingRemainder(dividingBy:w)
            let depth=(Double(i)*35.38).truncatingRemainder(dividingBy:h-y-6)
            rect(x,y+depth,12+Double(i%5)*11,1.6,0.8,0xffefd4,0.27)
        }
        // A vermilion footbridge reflected in the still water.
        at(w*0.34,y,min(1,w/520)) {
            for strand in [0.0,1.0] {
                at(0,strand*6) {
                    if strand>0 { c.scaleBy(x:1,y:-0.57);c.setAlpha(0.14) }
                    let ink=tone(0x833c37,0x54203c)
                    let red=tone(0xc9573c,0xbc4c52)
                    let rail=(0...36).map{ Double($0)*6-108 }
                    func deck(_ level:Double)->[Double] {
                        rail.flatMap { x in [x,level + x*x/363 - 30] }
                    }
                    stroke(deck(4),ink,13)
                    stroke(deck(-1),red,7)
                    for x in stride(from:-108.0,through:108.0,by:36) {
                        let v=x*x/363-30
                        rect(x-3,v-24,6,26,1,red)
                        oval(x,v-24,5,4,0xedb568)
                    }
                    stroke(deck(-20),red,5)
                    stroke(deck(-21),0xffc286,1.5)
                }
            }
        }
        for i in 0..<12 {
            let x=(Double(i)*169.9+23).truncatingRemainder(dividingBy:w)
            let yy=y+15+Double(i*19%44)
            at(x,yy,0.66+Double(i%3)*0.2) {
                oval(0,4,31,9,0x123043,0.2)
                oval(0,0,32,10,leaf)
                stroke([-8,-3,1,0,16,-9],0xb6e898,1,0.48)
                if i%3==0 {
                    for n in -2...2 {
                        at(0,-6,1,Double(n)*0.56) { oval(0,-8,4,10,n%2==0 ? 0xffc6bc:0xf98796) }
                    }
                    oval(0,-9,6,4,0xffdd89)
                }
            }
        }
        for i in 0..<32 {
            let x=(Double(i)*121.8+66).truncatingRemainder(dividingBy:w)
            let v=y-Double(i*31%97)+13
            glow(x,v,10,0xffde67,night ? 0.71:0.19)
            oval(x,v,1.94,1.94,0xffef8e)
        }
        // The boards extend beyond the near edge. Keep the pet's play area quiet.
        let floor=y+71
        wash(floor,h,tone(0xc6845d,0x654457),tone(0xffcf92,0x935f69))
        for i in 0..<9 {
            let v=floor+Double(i)*22
            stroke([0,v,w,v],0x583541,2,0.42)
            stroke([0,v+2,w,v+2],0xffe3aa,1,0.48)
        }
    }

    private func frameLandscape(_ snow: Bool, _ y: Double) {
        if snow {
            fir(46,y+51,1.38)
            fir(6,y+68,1.75)
            fir(w-15,y+45,1.5)
            for i in 0..<7 {
                oval(18+Double(i)*13,y+66-4*cos(Double(i)*1.7),22,9,0xf2fcff,0.9)
            }
        } else {
            for x in [21.0,w-21] {
                rect(x-10,y+16,20,63,6,tone(0x8d5441,0x492e46))
                oval(x,y+15,12,5,0xe4ab70)
                glow(x,y-7,39,0xffaf41,night ? 0.58:0.12)
                rect(x-11,y-21,22,32,9,0xf36d44)
                rect(x-7,y-19,14,27,6,0xffd06d)
                rect(x-8,y-24,16,5,2,0x683c3c)
                rect(x-8,y+9,16,5,2,0x683c3c)
            }
        }
    }
}

// Shared window illustration for the indoor room and Play.
extension RoomPainter {
    func gradient(
        _ start: CGPoint, _ end: CGPoint, _ colors: [CGColor],
        stops: [CGFloat]? = nil
    ) {
        let gradient = CGGradient(
            colorsSpace: CGColorSpace(name: CGColorSpace.sRGB)!,
            colors: colors as CFArray, locations: stops)!
        c.drawLinearGradient(
            gradient, start: start, end: end,
            options: [.drawsAfterEndLocation, .drawsBeforeStartLocation])
    }

    func bay(_ scene: PlayScene) {
        // The arched window frames a view of the environment chosen in Play.
        func arch(_ inset: Double) -> CGPath {
            let p = CGMutablePath()
            let r = 135 - inset
            p.move(to: CGPoint(x: -r, y: -inset))
            p.addLine(to: CGPoint(x: -r, y: -95))
            p.addArc(
                center: CGPoint(x: 0, y: -95), radius: r, startAngle: .pi, endAngle: 2 * .pi,
                clockwise: false)
            p.addLine(to: CGPoint(x: r, y: -inset))
            p.closeSubpath()
            return p
        }
        func fillArch(_ inset: Double, _ n: Int) {
            c.addPath(arch(inset))
            c.setFillColor(color(n))
            c.fillPath()
        }
        let shade = tone(0xa75d41, 0x36213b)
        let trim = tone(0xfff7dd, 0xf2b780)
        let frame = tone(0xebbc80, 0xa36659)
        at(0, 5) { fillArch(-3, shade) }
        fillArch(-2, frame)
        fillArch(1, trim)
        fillArch(9, frame)
        fillArch(13, shade)
        c.saveGState()
        c.addPath(arch(16))
        c.clip()
        if scene == .alpine || scene == .pond {
            at(-173,-242,0.63) {
                RoomPainter(c:c, w:550, h:396, night:night).hearthLandscape(scene,throughWindow:true)
            }
        } else {
        gradient(
            CGPoint(x: 0, y: -231), .zero,
            [color(tone(0x7ac9f3, 0x212447)), color(tone(0xfceacb, 0x71649b))])
        if night { at(-118, 0) { stars(225, -204, 145) } }
        at(-62, -161, 0.63) { cloud(0, 0, 1) }
        glow(44, -165, 71, 0xffefbe, 0.41)
        skyLight(44, -165, 19)
        if !night { cloud(99, -122, 0.76) }
        outside(scene)
        }
        fill([-100, -240, -58, -240, -200, 0, -242, 0], 0xffffff, 0.08)
        fill([26, -218, 49, -218, -76, 0, -99, 0], 0xffffff, 0.07)
        fill([57, -218, 63, -218, -62, 0, -68, 0], 0xffffff, 0.1)
        for x in [-70.0, 70] {
            rect(x - 4, -230, 8, 230, 2, frame)
            rect(x - 3, -230, 4.2, 230, 1, trim)
        }
        rect(-134, -116, 268, 8, 0, frame)
        rect(-134, -116, 268, 4, 0, trim)
        c.restoreGState()
        rect(-147, -7, 294, 20, 6, shade)
        rect(-148, -11, 296, 13, 6, frame)
        rect(-148, -11, 296, 6, 3, trim)
        for side in [-1.0, 1.0] {
            at(0, 0) {
                c.scaleBy(x: side, y: 1)
                drape()
            }
        }
        garland()
    }

    private func outside(_ scene: PlayScene) {
        for (j, shade) in [tone(0x80b8ab, 0x625b8c), tone(0x6f9b85, 0x514d77)].enumerated() {
            for i in -2...2 {
                let y = (j == 0 ? -29.0 : -20.0) + 18 * cos(Double(i) * 1.4 + Double(j))
                oval(Double(i) * 124 + Double(j) * 61, y, 99, 57, shade)
            }
        }
        if scene == .coast {
            c.saveGState()
            c.clip(to: CGRect(x: -140, y: -78, width: 280, height: 78))
            gradient(
                CGPoint(x: 0, y: -78), .zero,
                [color(tone(0x4eabc7, 0x3a4e79)), color(tone(0x98e0d9, 0x576d9a))])
            c.restoreGState()
            for i in 0..<20 {
                rect(Double((i * 69) % 222) - 103, -76 + Double(i) * 3, 23, 1.6, 0.8, 0xffedce, 0.49)
            }
            fill([76, -71, 115, -71, 106, -64, 83, -64], tone(0xb25a39, 0x803854))
            fill([90, -73, 90, -110, 73, -73], 0xffe3af)
            fill([93, -73, 93, -107, 109, -73], 0xd36756)
        } else {
            for i in 0..<11 {
                let x = Double(i * 28 - 140)
                let y = -50 - Double((i * 41) % 37)
                let forest = tone(
                    i.isMultiple(of: 2) ? 0x528b6e : 0x649d75, i.isMultiple(of: 2) ? 0x35395f : 0x42476c)
                if scene == .orchard {
                    oval(x, y, 28, 24, forest)
                    oval(x - 8, y - 12, 15, 17, forest)
                    for j in 0..<3 {
                        oval(
                            x - 13 + 11 * Double(j), y + (j == 0 ? 2 : -6), 3.6, 4.2,
                            tone(0xe66844, 0xc76157))
                    }
                } else {
                    fill([x - 23, y + 32, x, y - 31, x + 23, y + 32], forest)
                }
                rect(x - 2, y + 17, 4, 30, 2, 0x725057)
            }
            oval(0, 0, 200, 53, tone(0x89b575, 0x354562))
            if scene == .sunroom {
                for x in [-86.0, 13, 99] {
                    rect(x - 17, -68, 34, 30, 2, tone(0xffcc90, 0x9d6571))
                    fill([x - 23, -68, x, -89, x + 23, -68], tone(0xbf614a, 0x633f5f))
                    for dx in [-10.0, 4] { rect(x + dx, -61, 7, 9, 1, tone(0x845550, 0xffd57a)) }
                }
            }
        }
    }

    private func drape() {
        let left = tone(0xb74f3e, 0x663952)
        let cloth = tone(0xf49362, 0x9d5572)
        let stripe = tone(0xffb478, 0xbe7780)
        rect(90, -184, 73, 6, 3, tone(0xb27144, 0x854858))
        oval(162, -181, 6, 6, tone(0xd79754, 0xecaf69))
        func fold(_ x: Double, _ width: Double, _ shade: Int) {
            let shape = CGMutablePath()
            shape.move(to: CGPoint(x: x, y: -179))
            shape.addQuadCurve(
                to: CGPoint(x: 132 + (x - 94) * 0.20, y: -66),
                control: CGPoint(x: x - 5, y: -112))
            shape.addQuadCurve(to: CGPoint(x: x + 14, y: -6), control: CGPoint(x: x + 17, y: -45))
            shape.addQuadCurve(to: CGPoint(x: x + width, y: -6), control: CGPoint(x: x + 22, y: 2))
            shape.addLine(to: CGPoint(x: x + width, y: -179))
            shape.closeSubpath()
            c.addPath(shape)
            c.setFillColor(color(shade))
            c.fillPath()
        }
        fold(96, 58, left)
        fold(99, 51, cloth)
        fold(109, 31, stripe)
        fold(117, 25, cloth)
        rect(128, -70, 30, 9, 4.5, 0xffcd70)
        rect(129, -69, 27, 3, 1.5, 0xffecab)
        stroke([156, -64, 159, -52, 158, -47], 0xf7be53, 2.2)
        oval(158, -46, 3.3, 5, 0xfed889)
    }

    private func garland() {
        for side in [-1.0, 1.0] {
            at(0, 0) {
                c.scaleBy(x: side, y: 1)
                let cord = (0...20).flatMap { i -> [Double] in
                    let t = Double(i) / 20
                    return [32 + t * 204, -225 + 55 * t + sin(t * .pi) * 23]
                }
                stroke(cord, tone(0xae6748, 0x2c2139), 1.7, 0.82)
                for i in [2, 5, 8, 11, 14, 17, 20] {
                    let x = cord[2 * i]
                    let y = cord[2 * i + 1]
                    stroke([x, y, x, y + 5], tone(0xac6947, 0x2c2139), 2.2)
                    if night { glow(x, y + 9, 17, 0xffbf55, 0.6) }
                    if i == 5 || i == 14 {
                        spark(x, y + 10, 8, 0xffe186)
                    } else {
                        oval(x, y + 9, 3.5, 4.7, tone(0xfff6cb, 0xffdf81))
                    }
                }
            }
        }
    }
}
