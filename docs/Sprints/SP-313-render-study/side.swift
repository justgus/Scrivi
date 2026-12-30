import AppKit
// side <dir> <names...>: rows of mac | linux 6.10 | linux 6.4, labelled
let a = CommandLine.arguments, base = a[1], out = a[2], cols = a[3].split(separator: ",").map(String.init)
let names = Array(a.dropFirst(4)), w = 700, h = 100, top = 24
let rep = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: w * cols.count * 2, pixelsHigh: (h * names.count + top) * 2, bitsPerSample: 8, samplesPerPixel: 4, hasAlpha: true, isPlanar: false, colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0)!
rep.size = NSSize(width: w * cols.count, height: h * names.count + top)
NSGraphicsContext.current = NSGraphicsContext(bitmapImageRep: rep)
NSColor.white.setFill(); NSRect(x: 0, y: 0, width: w * cols.count, height: h * names.count + top).fill()
let H = h * names.count + top
for (c, col) in cols.enumerated() {
    let parts = col.split(separator: ":").map(String.init)
    (parts[1] as NSString).draw(at: NSPoint(x: c * w + 10, y: H - 20), withAttributes: [.font: NSFont.boldSystemFont(ofSize: 13)])
    for (r, n) in names.enumerated() {
        NSImage(contentsOfFile: "\(base)/\(parts[0])/\(n).png")?.draw(in: NSRect(x: c * w, y: H - top - (r + 1) * h, width: w - 2, height: h))
    }
}
try! rep.representation(using: .png, properties: [:])!.write(to: URL(fileURLWithPath: out))
