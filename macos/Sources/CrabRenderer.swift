import CoreGraphics

// The v0.3 guest: an original little crab, drawn in cat units. Its right edge is `distance` left of the cat's box
// and its feet stand on the perch line.
enum CrabRenderer {
    static let footprint = CGSize(width: 30, height: 18)

    private static let shell = CGColor(srgbRed: 0.89, green: 0.34, blue: 0.18, alpha: 1)
    private static let shade = CGColor(srgbRed: 0.62, green: 0.2, blue: 0.1, alpha: 1)
    private static let eyeWhite = CGColor(srgbRed: 0.98, green: 0.97, blue: 0.94, alpha: 1)
    private static let pupil = CGColor(srgbRed: 0.1, green: 0.08, blue: 0.09, alpha: 1)

    // `walk` advances with the distance travelled, so the legs step only while the crab moves.
    // `blink` runs 0 (open) to 1 (shut).
    static func draw(in g: CGContext, distance: CGFloat, walk: CGFloat, blink: CGFloat, alpha: CGFloat) {
        g.saveGState()
        defer { g.restoreGState() }
        g.translateBy(x: -distance - footprint.width, y: CGFloat(CatGeometry.cornerY) - footprint.height)
        g.setAlpha(alpha)
        g.beginTransparencyLayer(auxiliaryInfo: nil)
        defer { g.endTransparencyLayer() }

        g.setLineCap(.round)
        g.setStrokeColor(shade)
        g.setLineWidth(1.2)
        for (i, x) in [7.0, 10.0, 13.0].enumerated() {
            let step = 0.9 * sin(walk + CGFloat(i) * 2.1)
            g.move(to: CGPoint(x: x, y: 13))
            g.addLine(to: CGPoint(x: x - 4 + step, y: 17.2))
            g.move(to: CGPoint(x: 30 - x, y: 13))
            g.addLine(to: CGPoint(x: 34 - x - step, y: 17.2))
        }
        g.setLineWidth(1.6)
        g.move(to: CGPoint(x: 7, y: 11))
        g.addLine(to: CGPoint(x: 4.5, y: 9))
        g.move(to: CGPoint(x: 23, y: 11))
        g.addLine(to: CGPoint(x: 25.5, y: 9))
        g.setLineWidth(0.9)
        for x in [12.0, 18.0] {
            g.move(to: CGPoint(x: x, y: 8))
            g.addLine(to: CGPoint(x: x, y: 3.5))
        }
        g.strokePath()

        g.setFillColor(shell)
        g.setStrokeColor(shade)
        g.setLineWidth(0.8)
        let body = CGRect(x: 5, y: 7, width: 20, height: 9)
        for rect in [body, CGRect(x: 0.6, y: 5, width: 6, height: 6), CGRect(x: 23.4, y: 5, width: 6, height: 6)] {
            g.addEllipse(in: rect)
        }
        g.drawPath(using: .fillStroke)
        // The pincers' gap, cut out of each claw.
        g.setBlendMode(.clear)
        for x in [0.4, 29.6] {
            g.move(to: CGPoint(x: x, y: 7.2))
            g.addLine(to: CGPoint(x: x + (x < 15 ? 3 : -3), y: 8))
            g.addLine(to: CGPoint(x: x, y: 8.8))
            g.closePath()
        }
        g.fillPath()
        g.setBlendMode(.normal)

        let open = 1 - 0.85 * min(max(blink, 0), 1)
        g.setFillColor(open < 0.5 ? shade : eyeWhite)
        for x in [12.0, 18.0] {
            g.addEllipse(in: CGRect(x: x - 1.8, y: 2.6 - 1.8 * open, width: 3.6, height: 3.6 * open))
        }
        g.fillPath()
        // It keeps an eye on the cat, who is to its right.
        if open >= 0.5 {
            g.setFillColor(pupil)
            for x in [12.6, 18.6] {
                g.addEllipse(in: CGRect(x: x - 0.9, y: 2.6 - 0.9 * open, width: 1.8, height: 1.8 * open))
            }
            g.fillPath()
        }
    }
}
