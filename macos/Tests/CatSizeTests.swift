import CoreGraphics

func catSizeTests() {
    check(CatSize.snapped(1) == 1 && CatSize.snapped(0.5) == 0.5 && CatSize.snapped(1.5) == 1.5, "presets stay as they are")
    check(CatSize.snapped(0.2) == 0.5 && CatSize.snapped(9) == 1.5, "sizes stay within 50%–150%")
    check(CatSize.snapped(0.98) == 1 && CatSize.snapped(1.27) == 1.25 && CatSize.snapped(0.72) == 0.75,
          "a size near a tick lands on it")
    check(CatSize.snapped(0.86) == 0.85 && CatSize.snapped(1.11) == 1.1, "elsewhere it moves in 5% steps")
    check(CatSize.percent(1.25) == "125%" && CatSize.percent(0.5) == "50%", "the size reads as a percentage")
    check(CatSize.stored(nil) == 1 && CatSize.stored(3) == 1.5 && CatSize.stored(0.75) == 0.75 && CatSize.stored(.nan) == 1,
          "a stored size is checked before use")

    let screen = CGRect(x: 0, y: 0, width: 1440, height: 900)
    let work = CGRect(x: 0, y: 25, width: 1440, height: 875)
    let window = CGRect(x: 100, y: 400, width: 800, height: 400)
    let normal = findPlacement(frame: window, screen: screen, work: work)
    let big = findPlacement(frame: window, screen: screen, work: work, size: 1.5)
    let small = findPlacement(frame: window, screen: screen, work: work, size: 0.5)
    check(normal == findPlacement(frame: window, screen: screen, work: work, size: 1), "100% is the usual cat")
    check(big?.scale == 1.5 && big?.size.width == CGFloat(CatGeometry.width) * 1.5, "150% draws the cat half as large again")
    check(small?.scale == 0.5 && small?.topPadding == CGFloat(CatGeometry.topPadding) / 2, "50% draws it at half size")
    // The corner is the same point of the window at every size.
    for placement in [normal, big, small].compactMap({ $0 }) {
        let corner = CGPoint(x: placement.origin.x + CGFloat(CatGeometry.cornerX) * placement.scale,
                             y: placement.origin.y + placement.topPadding + CGFloat(CatGeometry.cornerY) * placement.scale)
        check(abs(corner.x - window.maxX) < 0.01 && abs(corner.y - window.minY) < 0.01,
              "the cat keeps its paws on the window's corner at \(placement.scale)")
    }
    let tiny = CGRect(x: 0, y: 0, width: 200, height: 300)
    check(findPlacement(frame: CGRect(x: 10, y: 150, width: 150, height: 100), screen: tiny, work: tiny, size: 1.5)?.scale
          ?? 0 <= 200 / CGFloat(CatGeometry.width), "a large cat still shrinks to fit a small screen")
}
