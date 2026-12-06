import CoreGraphics
import Foundation
import ImageIO
import UniformTypeIdentifiers

// EP-064 S1 (SP-267 Q6–Q8, T-0800): what a PDF says of itself, read on the platform — the core reads no PDF. Its info
// dictionary, page count and encryption feed `arcadeAdmit(pdf:)`; its first page, rendered to a PNG, is the cover
// (`coverPath`), proportions kept. Core Graphics alone, so it is the same on every Apple platform.
enum ArcadePDF {

    /// The PDF's facts and, unless it is locked, its first page as a PNG in the temporary folder (the caller passes its path to
    /// the admit; the core copies it). nil: not a readable PDF.
    static func read(_ url: URL, coverWidth: CGFloat = 1200) -> (facts: ArcadePDFFacts, coverPath: String?)? {
        guard let doc = CGPDFDocument(url as CFURL) else { return nil }
        var facts = ArcadePDFFacts(pages: doc.numberOfPages, encrypted: doc.isEncrypted)
        if doc.isUnlocked, let info = doc.info {
            func text(_ key: String) -> String? {
                var s: CGPDFStringRef?
                guard CGPDFDictionaryGetString(info, key, &s), let s, let t = CGPDFStringCopyTextString(s) as String? else { return nil }
                let trimmed = t.trimmingCharacters(in: .whitespacesAndNewlines)
                return trimmed.isEmpty ? nil : trimmed
            }
            facts.title = text("Title")
            facts.author = text("Author")
            facts.subject = text("Subject")
            facts.keywords = text("Keywords")
        }
        guard doc.isUnlocked, let page = doc.page(at: 1) else { return (facts, nil) }
        return (facts, firstPagePNG(page, width: coverWidth))
    }

    private static func firstPagePNG(_ page: CGPDFPage, width: CGFloat) -> String? {
        let box = page.getBoxRect(.cropBox)
        let rotated = page.rotationAngle % 180 != 0
        let size = rotated ? CGSize(width: box.height, height: box.width) : box.size
        guard size.width > 0, size.height > 0 else { return nil }
        let scale = width / size.width
        let pixels = CGSize(width: (size.width * scale).rounded(), height: (size.height * scale).rounded())
        guard let ctx = CGContext(data: nil, width: Int(pixels.width), height: Int(pixels.height), bitsPerComponent: 8, bytesPerRow: 0,
                                  space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGImageAlphaInfo.noneSkipLast.rawValue)
        else { return nil }
        ctx.setFillColor(CGColor(red: 1, green: 1, blue: 1, alpha: 1))
        ctx.fill(CGRect(origin: .zero, size: pixels))
        ctx.concatenate(page.getDrawingTransform(.cropBox, rect: CGRect(origin: .zero, size: pixels), rotate: 0,
                                                 preserveAspectRatio: true))
        ctx.drawPDFPage(page)
        guard let image = ctx.makeImage() else { return nil }
        let url = FileManager.default.temporaryDirectory.appendingPathComponent("inkwyn-cover-\(UUID().uuidString).png")
        guard let dest = CGImageDestinationCreateWithURL(url as CFURL, UTType.png.identifier as CFString, 1, nil) else { return nil }
        CGImageDestinationAddImage(dest, image, nil)
        return CGImageDestinationFinalize(dest) ? url.path : nil
    }
}
