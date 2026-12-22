import AppKit
import CoreText
import ScriviCore

let fonts = "/Users/justgus/Xcode-Projects/Inkwyn/Resources/Fonts/"
for f in ["Figtree/Figtree[wght].ttf", "Newsreader/Newsreader[opsz,wght].ttf", "CrimsonPro/CrimsonPro[wght].ttf"] {
    CTFontManagerRegisterFontsForURL(URL(fileURLWithPath: fonts + f) as CFURL, .process, nil)
}
typealias C = CGContext
func rgb(_ r: Double, _ g: Double, _ b: Double, _ a: Double = 1) -> CGColor { CGColor(srgbRed: r, green: g, blue: b, alpha: a) }
struct Look { let dark: Bool
    var ground: CGColor { dark ? rgb(0.10, 0.17, 0.13) : rgb(0.95, 0.91, 0.82) }
    var line: CGColor { dark ? rgb(0.72, 0.84, 0.74, 0.34) : rgb(0.42, 0.32, 0.20, 0.34) }
    var ink: CGColor { dark ? rgb(0.90, 0.93, 0.80) : rgb(0.30, 0.21, 0.11) }
    var lit: CGColor { dark ? rgb(1, 1, 0.9, 0.20) : rgb(1, 1, 1, 0.95) }
    var teal: CGColor { dark ? rgb(0.36, 0.78, 0.74) : rgb(0.05, 0.45, 0.45) }
}
/// Every curve becomes straight cuts: `cuts` per curve.
func carved(_ p: CGPath, cuts: Int) -> CGPath {
    let o = CGMutablePath(); var at = CGPoint.zero
    p.applyWithBlock { e in
        let q = e.pointee.points
        func put(_ f: (Double) -> CGPoint) { for i in 1...cuts { o.addLine(to: f(Double(i) / Double(cuts))) } }
        switch e.pointee.type {
        case .moveToPoint: at = q[0]; o.move(to: at)
        case .addLineToPoint: at = q[0]; o.addLine(to: at)
        case .addQuadCurveToPoint:
            let a = at, b = q[0], c = q[1]
            put { t in let u = 1 - t; return CGPoint(x: u*u*a.x + 2*u*t*b.x + t*t*c.x, y: u*u*a.y + 2*u*t*b.y + t*t*c.y) }; at = c
        case .addCurveToPoint:
            let a = at, b = q[0], c = q[1], d = q[2]
            put { t in let u = 1 - t; return CGPoint(x: u*u*u*a.x + 3*u*u*t*b.x + 3*u*t*t*c.x + t*t*t*d.x, y: u*u*u*a.y + 3*u*u*t*b.y + 3*u*t*t*c.y + t*t*t*d.y) }; at = d
        case .closeSubpath: o.closeSubpath()
        @unknown default: break
        }
    }
    return o
}
func letters(_ s: String, _ font: String, _ size: Double, wght: Double, track: Double, cuts: Int?) -> CGPath {
    var f = CTFontCreateWithName(font as CFString, size, nil)
    f = CTFontCreateCopyWithAttributes(f, size, nil, CTFontDescriptorCreateWithAttributes([kCTFontVariationAttribute: [0x77676874: wght]] as CFDictionary))
    let line = CTLineCreateWithAttributedString(NSAttributedString(string: s, attributes: [.init(kCTFontAttributeName as String): f, .kern: track]))
    let out = CGMutablePath()
    for run in CTLineGetGlyphRuns(line) as! [CTRun] {
        let rf = (CTRunGetAttributes(run) as NSDictionary)[kCTFontAttributeName] as! CTFont
        let n = CTRunGetGlyphCount(run); var g = [CGGlyph](repeating: 0, count: n), p = [CGPoint](repeating: .zero, count: n)
        CTRunGetGlyphs(run, CFRange(), &g); CTRunGetPositions(run, CFRange(), &p)
        for i in 0..<n { if let gp = CTFontCreatePathForGlyph(rf, g[i], nil) {
            out.addPath(cuts.map { $0 < 0 ? hewn(gp, size * 0.034) : carved(gp, cuts: $0) } ?? gp, transform: .init(translationX: p[i].x, y: p[i].y)) } }
    }
    return out
}
/// Bolder: from each letter keep only the corners that matter (Douglas-Peucker), so a bowl becomes a few strokes.
func hewn(_ p: CGPath, _ tol: Double) -> CGPath {
    let o = CGMutablePath(); var pts: [CGPoint] = []
    func dp(_ a: [CGPoint]) -> [CGPoint] {
        guard a.count > 2 else { return a }
        let s = a[0], e = a[a.count-1], l = hypot(e.x-s.x, e.y-s.y); var m = 0.0, k = 0
        for i in 1..<a.count-1 { let d = l < 0.01 ? hypot(a[i].x-s.x, a[i].y-s.y) : abs((e.x-s.x)*(s.y-a[i].y)-(s.x-a[i].x)*(e.y-s.y))/l; if d > m { m = d; k = i } }
        return m <= tol ? [s, e] : dp(Array(a[0...k])).dropLast() + dp(Array(a[k...]))
    }
    var keep: Set<Int> = [], at = CGPoint.zero   // the ends of straight strokes stay exactly where the letter has them
    func flush() {
        guard pts.count > 3 else { pts = []; keep = []; return }
        if keep.isEmpty { keep = [0, pts.count / 4, pts.count / 2, pts.count * 3 / 4] }
        let k = keep.sorted(), ring = Array(pts[k[0]...]) + Array(pts[..<k[0]]) + [pts[k[0]]], cut = k.map { $0 - k[0] } + [pts.count]
        var q: [CGPoint] = []
        for i in 0..<cut.count-1 { q += dp(Array(ring[cut[i]...cut[i+1]])).dropLast() }
        o.addLines(between: q); o.closeSubpath(); pts = []; keep = []
    }
    p.applyWithBlock { e in
        let q = e.pointee.points
        func curve(_ f: (Double) -> CGPoint) { for i in 1...6 { pts.append(f(Double(i) / 6)) }; at = pts.last! }
        switch e.pointee.type {
        case .moveToPoint: flush(); at = q[0]; pts = [at]
        case .addLineToPoint:
            if hypot(q[0].x - at.x, q[0].y - at.y) > tol * 2.4 { keep.insert(pts.count - 1); keep.insert(pts.count) }
            at = q[0]; pts.append(at)
        case .addQuadCurveToPoint: let a = at, b = q[0], c = q[1]
            curve { t in let u = 1 - t; return CGPoint(x: u*u*a.x + 2*u*t*b.x + t*t*c.x, y: u*u*a.y + 2*u*t*b.y + t*t*c.y) }
        case .addCurveToPoint: let a = at, b = q[0], c = q[1], d = q[2]
            curve { t in let u = 1 - t; return CGPoint(x: u*u*u*a.x + 3*u*u*t*b.x + 3*u*t*t*c.x + t*t*t*d.x, y: u*u*u*a.y + 3*u*u*t*b.y + 3*u*t*t*c.y + t*t*t*d.y) }
        case .closeSubpath: flush()
        @unknown default: break
        }
    }
    flush(); return o
}
enum Orn { case keep, hall, arcade, trunk, none }
func ornament(_ c: C, _ o: Orn, at x: Double, _ y: Double, dir d: Double, _ k: Double, _ col: CGColor) {
    c.saveGState(); c.translateBy(x: x, y: y); c.scaleBy(x: d * k, y: k); c.setStrokeColor(col); c.setLineWidth(1.6); c.setLineCap(.round); c.setLineJoin(.miter)
    func poly(_ n: Int, _ r: Double, _ cx: Double, _ rot: Double) { for i in 0...n { let a = rot + 2 * .pi * Double(i) / Double(n); let p = CGPoint(x: cx + r*cos(a), y: r*sin(a)); i == 0 ? c.move(to: p) : c.addLine(to: p) }; c.strokePath() }
    func seg(_ a: Double, _ b: Double, _ y: Double = 0, _ y2: Double = 0) { c.move(to: .init(x: a, y: y)); c.addLine(to: .init(x: b, y: y2)); c.strokePath() }
    switch o {
    case .keep: c.strokeEllipse(in: .init(x: 6, y: -11, width: 22, height: 22)); c.strokeEllipse(in: .init(x: 12, y: -5, width: 10, height: 10)); seg(28, 120); c.strokeEllipse(in: .init(x: 120, y: -3, width: 6, height: 6)); seg(40, 92, 6, 6)
    case .hall: seg(6, 60); seg(60, 84, 0, 12); seg(60, 88, 0, -10); seg(84, 122, 12, 12); seg(36, 54, 0, 14); seg(40, 58, 0, -13); seg(88, 112, -10, -10)
    case .arcade: c.move(to: .init(x: 6, y: -12)); c.addLine(to: .init(x: 6, y: 2)); c.addLine(to: .init(x: 14, y: 12)); c.addLine(to: .init(x: 24, y: 12)); c.addLine(to: .init(x: 32, y: 2)); c.addLine(to: .init(x: 32, y: -12)); c.strokePath(); seg(0, 124, -12, -12); seg(19, 19, -12, 4)
    case .trunk: poly(5, 12, 18, .pi/2); poly(5, 6, 18, .pi/2); seg(30, 108); poly(4, 6, 114, 0)
    case .none: break
    }
    c.restoreGState()
}
/// The inscription: cut into the Ground (a lit lower edge), its place's own line-work either side.
func inscribe(_ c: C, _ s: String, _ o: Orn, centre: CGPoint, size: Double, look: Look, font: String = "Figtree", wght: Double = 550, cuts: Int? = -1, enabled: Bool = true, orn: Bool = true) {
    let path = letters(s, font, size, wght: wght, track: s.unicodeScalars.contains { (0x600...0x6ff).contains($0.value) } ? 0 : size * 0.07, cuts: cuts), b = path.boundingBoxOfPath
    var t = CGAffineTransform(translationX: centre.x - b.midX, y: centre.y - b.midY); let p = path.copy(using: &t)!
    if enabled {
        c.saveGState(); c.setShadow(offset: .zero, blur: size * 0.55, color: look.ground); c.addPath(p); c.setFillColor(look.ground)
        for _ in 0..<4 { c.addPath(p); c.fillPath() }; c.restoreGState()   // the Ground quiets behind the words
        var lo = CGAffineTransform(translationX: 0, y: -1.6); c.addPath(p.copy(using: &lo)!); c.setFillColor(look.lit); c.fillPath()
        c.addPath(p); c.setFillColor(look.ink); c.fillPath()
    } else { c.addPath(p); c.setStrokeColor(look.line.copy(alpha: 0.75)!); c.setLineWidth(1.1); c.strokePath() }
    if orn { let k = size / 44, y = centre.y, col = enabled ? look.teal : look.line
        ornament(c, o, at: centre.x + b.width/2 + 14*k, y, dir: 1, k, col); ornament(c, o, at: centre.x - b.width/2 - 14*k, y, dir: -1, k, col) }
}
func core(_ f: (UnsafePointer<CChar>?) -> UnsafePointer<CChar>?, _ j: String) -> [String: Any] {
    let r = j.withCString { f($0) }!; let d = Data(String(cString: r).utf8); let o = try! JSONSerialization.jsonObject(with: d) as! [String: Any]
    return (o["value"] ?? o["data"] ?? o["result"] ?? o) as! [String: Any]
}
func num(_ a: Any?) -> Double { (a as? NSNumber)?.doubleValue ?? 0 }
func ground(_ c: C, _ g: [String: Any], _ r: CGRect, _ look: Look) {
    let side = min(r.width, r.height); c.setStrokeColor(look.line)
    for p in g["primitives"] as! [[String: Any]] {
        let x = r.minX + num(p["x"]) * r.width, y = r.minY + num(p["y"]) * r.height; c.setLineWidth(max(num(p["width"]) * side / 700, 0.6))
        if let pts = p["points"] as? [NSNumber] {
            let a = num(p["angle"])
            for k in [1.0, num(p["inset"])] where k > 0 {
                for i in 0..<pts.count/2 { let u = pts[2*i].doubleValue*k*side, v = pts[2*i+1].doubleValue*k*side; let q = CGPoint(x: x + u*cos(a) - v*sin(a), y: y + u*sin(a) + v*cos(a)); i == 0 ? c.move(to: q) : c.addLine(to: q) }
                c.closePath(); c.strokePath() }
        } else {
            let q = num(p["r"]) * side; c.strokeEllipse(in: .init(x: x-q, y: y-q, width: 2*q, height: 2*q))
            if p["r2"] != nil { let q2 = num(p["r2"]) * side; c.strokeEllipse(in: .init(x: x-q2+num(p["ox"])*side, y: y-q2+num(p["oy"])*side, width: 2*q2, height: 2*q2)) }
        }
    }
}
func small(_ c: C, _ s: String, _ x: Double, _ y: Double, _ size: Double, _ col: CGColor, bold: Bool = false, centred: Bool = false) {
    let l = CTLineCreateWithAttributedString(NSAttributedString(string: s, attributes: [.font: NSFont.systemFont(ofSize: size, weight: bold ? .semibold : .regular), .foregroundColor: NSColor(cgColor: col)!]))
    c.textPosition = .init(x: centred ? x - CTLineGetTypographicBounds(l, nil, nil, nil)/2 : x, y: y); CTLineDraw(l, c)
}
func image(_ name: String, _ w: Double, _ h: Double, _ draw: (C) -> Void) {
    let c = C(data: nil, width: Int(w*2), height: Int(h*2), bitsPerComponent: 8, bytesPerRow: 0, space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
    c.scaleBy(x: 2, y: 2); draw(c)
    try! NSBitmapImageRep(cgImage: c.makeImage()!).representation(using: .png, properties: [:])!.write(to: URL(fileURLWithPath: CommandLine.arguments[1] + "/" + name))
}
func fill(_ c: C, _ r: CGRect, _ l: Look) { c.setFillColor(l.ground); c.fill(r) }

// 1 — lettering, by language
image("1-lettering.png", 1500, 1000) { c in
    let kinds: [(String, String, Double, Int?)] = [("A  Straight cuts, plain letters (Figtree)", "Figtree", 500, 1), ("B  Bolder cuts: only a few strokes to each curve (Figtree)", "Figtree", 550, -1), ("C  Straight cuts, book letters (Crimson Pro)", "Crimson Pro", 600, 1), ("D  No cuts, for comparison (Crimson Pro)", "Crimson Pro", 600, nil)]
    for (j, l) in [Look(dark: false), Look(dark: true)].enumerated() {
        let x0 = Double(j) * 750; fill(c, .init(x: x0, y: 0, width: 750, height: 1000), l)
        for (i, k) in kinds.enumerated() {
            let y = 1000 - Double(i) * 250
            small(c, k.0, x0 + 24, y - 32, 14, l.ink)
            inscribe(c, "Begin a Story", .keep, centre: .init(x: x0 + 375, y: y - 90), size: 50, look: l, font: k.1, wght: k.2, cuts: k.3)
            for (n, s) in ["Начать историю", "Commencer une œuvre", "物語をはじめる", "ابدأ قصة"].enumerated() {
                inscribe(c, s, .none, centre: .init(x: x0 + (n % 2 == 0 ? 200 : 540), y: y - (n < 2 ? 157 : 207)), size: 27, look: l, font: k.1, wght: k.2, cuts: k.3, orn: false)
            }
        }
    }
}
// 2 — the places, active and disabled
let keepG = core(scrivi_keep_ground, #"{"membership":["a","b","c","d"],"complexity":"balanced"}"#)
func trunkG(_ s: String) -> [String: Any] { core(scrivi_trunk_ground, "{\"seed\":\"\(s)\",\"complexity\":\"balanced\"}") }
image("2-places.png", 1500, 1290) { c in
    let rows: [(String, Orn, String, [String: Any]?, Bool)] = [("The Keep", .keep, "Begin a Story", keepG, true), ("The Hall", .hall, "Tell a Story", nil, true), ("The Arcade", .arcade, "Add a Story", nil, true), ("The Trunk", .trunk, "Build a Mosaic", trunkG("the Trunk"), true), ("A Mosaic, something in the order", .trunk, "Begin a Story", trunkG("mosaic-1"), true), ("A Mosaic, nothing in the order: disabled", .trunk, "Begin a Story", trunkG("mosaic-2"), false)]
    for (j, l) in [Look(dark: false), Look(dark: true)].enumerated() { for (i, r) in rows.enumerated() {
        let b = CGRect(x: Double(j) * 750, y: 1290 - Double(i + 1) * 215, width: 750, height: 215)
        c.saveGState(); c.clip(to: b); fill(c, b, l); if let g = r.3 { ground(c, g, b.insetBy(dx: 0, dy: -120), l) }
        small(c, r.0, b.minX + 20, b.maxY - 26, 13, l.ink, bold: true)
        inscribe(c, r.2, r.1, centre: .init(x: b.midX, y: b.minY + 80), size: 50, look: l, enabled: r.4); c.restoreGState()
    } }
}
// 3 — the Trunk with tabs, and a Mosaic
func window(_ c: C, _ b: CGRect, _ l: Look, seed: String, shown: Int, words: String, on: Bool) {
    c.saveGState(); c.clip(to: b); fill(c, b, l); ground(c, trunkG(seed), b, l)
    let tabs = ["The Trunk", "Night scenes", "The two brothers", "Untitled, 21 Dec"], w = 150.0, x0 = b.midX - w * 2, y = b.maxY - 84
    c.setFillColor(l.dark ? rgb(1,1,1,0.10) : rgb(0,0,0,0.07)); c.addPath(CGPath(roundedRect: .init(x: x0, y: y, width: w*4, height: 30), cornerWidth: 15, cornerHeight: 15, transform: nil)); c.fillPath()
    c.setFillColor(l.dark ? rgb(0.33,0.43,0.36) : rgb(1,1,1)); c.addPath(CGPath(roundedRect: .init(x: x0 + w*Double(shown) + 2, y: y + 2, width: w - 4, height: 26), cornerWidth: 13, cornerHeight: 13, transform: nil)); c.fillPath()
    for (i, t) in tabs.enumerated() { small(c, t, x0 + w*(Double(i)+0.5), y + 10, 13, l.ink, bold: i == shown, centred: true) }
    if shown == 0 { c.setFillColor(l.dark ? rgb(0.16,0.24,0.19) : rgb(1,0.99,0.95)); c.addPath(CGPath(roundedRect: .init(x: b.midX-190, y: y-46, width: 380, height: 32), cornerWidth: 9, cornerHeight: 9, transform: nil)); c.fillPath(); small(c, "Search everything ever written", b.midX-174, y-35, 13, l.line.copy(alpha: 0.9)!) }
    for (i, r) in [CGRect(x: 110, y: 300, width: 150, height: 96), .init(x: 300, y: 250, width: 170, height: 120), .init(x: 510, y: 310, width: 150, height: 90)].enumerated() {
        let q = r.offsetBy(dx: b.minX, dy: b.minY - 40 + (shown == 0 ? 0 : 20)); c.saveGState(); c.setShadow(offset: .init(width: 0, height: -3), blur: 8, color: rgb(0,0,0,0.35)); c.setFillColor(l.dark ? rgb(0.20,0.29,0.23) : rgb(1,0.99,0.95)); c.addPath(CGPath(roundedRect: q, cornerWidth: 8, cornerHeight: 8, transform: nil)); c.fillPath(); c.restoreGState()
        small(c, ["The inn at dusk", "Letter from Lyon", "On the road"][i], q.minX + 12, q.maxY - 22, 12, l.ink, bold: true)
    }
    inscribe(c, words, .trunk, centre: .init(x: b.midX, y: b.minY + 76), size: 50, look: l, enabled: on); c.restoreGState()
}
image("3-trunk-and-mosaics.png", 1520, 1080) { c in
    fill(c, .init(x: 0, y: 0, width: 1520, height: 1080), Look(dark: true)); c.setFillColor(rgb(0.5,0.5,0.5)); c.fill(.init(x: 0, y: 0, width: 1520, height: 1080))
    for (j, l) in [Look(dark: false), Look(dark: true)].enumerated() {
        window(c, .init(x: Double(j)*765, y: 545, width: 755, height: 535), l, seed: "the Trunk", shown: 0, words: "Build a Mosaic", on: true)
        window(c, .init(x: Double(j)*765, y: 0, width: 755, height: 535), l, seed: "mosaic-1", shown: 1, words: "Begin a Story", on: true)
    }
}
