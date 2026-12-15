import AppKit

// Draw in the same 1024-point coordinate space as a macOS app icon master.
// The transparent margin also gives the hexagon room at small Dock sizes.
private let pixels = 1024
private let space = CGColorSpace(name: CGColorSpace.sRGB)!

private func color(_ rgb: UInt32, alpha: CGFloat = 1) -> CGColor {
    let r = CGFloat((rgb >> 16) & 255) / 255
    let g = CGFloat((rgb >> 8) & 255) / 255
    let b = CGFloat(rgb & 255) / 255
    return CGColor(colorSpace: space, components: [r, g, b, alpha])!
}

private func contour(_ points: [(CGFloat, CGFloat)]) -> CGPath {
    let path = CGMutablePath()
    path.move(to: CGPoint(x: points[0].0, y: points[0].1))
    for (x, y) in points.dropFirst() { path.addLine(to: CGPoint(x: x, y: y)) }
    path.closeSubpath()
    return path
}

private func fillGradient(
    _ context: CGContext, path: CGPath, colors: [CGColor],
    from start: CGPoint, to end: CGPoint
) {
    context.saveGState()
    context.addPath(path)
    context.clip()
    let gradient = CGGradient(colorsSpace: space, colors: colors as CFArray, locations: nil)!
    context.drawLinearGradient(gradient, start: start, end: end,
                               options: [.drawsBeforeStartLocation, .drawsAfterEndLocation])
    context.restoreGState()
}

private func stroke(_ context: CGContext, path: CGPath, color ink: CGColor, width: CGFloat) {
    context.addPath(path)
    context.setStrokeColor(ink)
    context.setLineWidth(width)
    context.setLineJoin(.round)
    context.strokePath()
}

private func icon() -> Data? {
    guard let ctx = CGContext(data: nil, width: pixels, height: pixels, bitsPerComponent: 8,
                              bytesPerRow: pixels * 4, space: space,
                              bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)
    else { return nil }
    ctx.translateBy(x: 0, y: CGFloat(pixels))
    ctx.scaleBy(x: 1, y: -1)

    let tile = CGPath(roundedRect: CGRect(x: 92, y: 82, width: 840, height: 840),
                      cornerWidth: 188, cornerHeight: 188, transform: nil)
    ctx.saveGState()
    ctx.setShadow(offset: .zero, blur: 20, color: color(0x020711, alpha: 0.44))
    ctx.addPath(tile)
    ctx.setFillColor(color(0x101822))
    ctx.fillPath()
    ctx.restoreGState()
    fillGradient(ctx, path: tile, colors: [color(0x263D50), color(0x132331), color(0x101623)],
                 from: CGPoint(x: 190, y: 100), to: CGPoint(x: 800, y: 920))
    stroke(ctx, path: tile, color: color(0x8EC5D6, alpha: 0.22), width: 3)

    let badge = contour([(512, 170), (802, 337), (802, 672),
                         (512, 839), (222, 672), (222, 337)])
    fillGradient(ctx, path: badge, colors: [color(0x203C4D), color(0x122B39), color(0x152536)],
                 from: CGPoint(x: 300, y: 250), to: CGPoint(x: 725, y: 760))
    ctx.saveGState()
    ctx.setShadow(offset: .zero, blur: 16, color: color(0x54CFE5, alpha: 0.34))
    stroke(ctx, path: badge, color: color(0x47869C), width: 12)
    ctx.restoreGState()
    stroke(ctx, path: badge, color: color(0x9DE8F0, alpha: 0.37), width: 3)

    // The broken rising stroke and detached diamonds echo the Liberty SFZ masthead.
    let ribbon = contour([(337, 649), (348, 598), (470, 367), (551, 461),
                          (476, 586), (559, 586), (627, 478), (695, 581),
                          (638, 649)])
    fillGradient(ctx, path: ribbon, colors: [color(0xB6F9FC), color(0x64E2F0), color(0x638FFF)],
                 from: CGPoint(x: 400, y: 413), to: CGPoint(x: 649, y: 680))
    let foldedEdge = contour([(559, 586), (627, 478), (695, 581), (638, 649), (519, 649)])
    fillGradient(ctx, path: foldedEdge, colors: [color(0x80F7F1), color(0x66CEFF), color(0x687AF8)],
                 from: CGPoint(x: 589, y: 497), to: CGPoint(x: 677, y: 654))
    let upperFacet = contour([(477, 352), (506, 300), (567, 346), (537, 402)])
    fillGradient(ctx, path: upperFacet, colors: [color(0xC6FAFB), color(0x76E7F4)],
                 from: CGPoint(x: 490, y: 302), to: CGPoint(x: 555, y: 394))
    let sideFacet = contour([(580, 408), (609, 364), (648, 409), (621, 459)])
    fillGradient(ctx, path: sideFacet, colors: [color(0x92F2F4), color(0x59CEF2)],
                 from: CGPoint(x: 596, y: 372), to: CGPoint(x: 636, y: 455))

    guard let image = ctx.makeImage() else { return nil }
    return NSBitmapImageRep(cgImage: image).representation(using: .png, properties: [:])
}

guard CommandLine.arguments.count == 2, let png = icon() else {
    FileHandle.standardError.write(Data("Usage: swift make-icon.swift /path/icon.png\n".utf8))
    exit(EXIT_FAILURE)
}
do {
    try png.write(to: URL(fileURLWithPath: CommandLine.arguments[1]), options: .atomic)
} catch {
    FileHandle.standardError.write(Data("Cannot write icon: \(error.localizedDescription)\n".utf8))
    exit(EXIT_FAILURE)
}
