import CoreGraphics

// The v0.3 guest: Moon, an original little crab in Terracotta, drawn in cat units. Its right edge is `distance` left
// of the cat's box and its feet stand on the perch line. Geometry matches the Windows reference stroke for stroke.
enum CrabRenderer {
    static let footprint = CGSize(width: 30, height: 18)
    static let bubbleScale: CGFloat = 2.5

    private static func color(_ rgb: UInt32, _ alpha: CGFloat = 1) -> CGColor {
        CGColor(srgbRed: CGFloat((rgb >> 16) & 0xFF) / 255, green: CGFloat((rgb >> 8) & 0xFF) / 255,
                blue: CGFloat(rgb & 0xFF) / 255, alpha: min(max(alpha, 0), 1))
    }

    private static let edge = color(0x683D38)
    private static let feet = color(0x884F42)
    private static let shell = color(0xD68164)
    private static let detail = color(0xFFE0B6)
    private static let eyeWhite = color(0xFFF2DF)
    private static let pupil = color(0x29242B)

    // `walk` advances with the distance travelled, so the legs step only while the crab moves.
    // `blink` runs 0 (open) to 1 (shut). `bubbleAge` is how long the held breath has been showing; `bubblePop`
    // runs 0 to 1 while it bursts.
    static func draw(in g: CGContext, distance: CGFloat, walk: CGFloat, blink: CGFloat, alpha: CGFloat,
                     bubbleAge: CGFloat = 0, bubblePop: CGFloat = 0) {
        g.saveGState()
        defer { g.restoreGState() }
        g.translateBy(x: -distance - footprint.width, y: CGFloat(CatGeometry.cornerY) - footprint.height)
        g.setAlpha(alpha)
        g.beginTransparencyLayer(auxiliaryInfo: nil)
        defer { g.endTransparencyLayer() }
        g.setLineJoin(.round)

        g.saveGState()
        g.clip(to: CGRect(origin: .zero, size: footprint))
        drawFeet(g, walk: walk)
        drawClaw(g, right: false)
        drawClaw(g, right: true)
        drawEyes(g, blink: blink)
        drawShell(g)
        g.restoreGState()
        drawBubble(g, age: bubbleAge, pop: bubblePop)
    }

    private static func fillStroke(_ g: CGContext, _ build: (CGMutablePath) -> Void) {
        let path = CGMutablePath()
        build(path)
        path.closeSubpath()
        g.addPath(path)
        g.setFillColor(shell)
        g.setStrokeColor(edge)
        g.setLineWidth(0.7)
        g.drawPath(using: .eoFillStroke)
    }

    private static func drawFeet(_ g: CGContext, walk: CGFloat) {
        g.setStrokeColor(feet)
        g.setLineWidth(1)
        g.setLineCap(.round)
        for direction: CGFloat in [-1, 1] {
            for i in 0..<3 {
                let phase = walk + 2.1 * CGFloat(i) + (direction > 0 ? 3.14159 : 0)
                let root = 7.8 - 2.9 * CGFloat(i)
                let reach = 1.25 * sin(phase)
                let lift = 1.2 * max(0, cos(phase))
                g.move(to: CGPoint(x: 15 + direction * root, y: 12.4))
                g.addLine(to: CGPoint(x: 15 + direction * (root + 1.8), y: 15))
                g.addLine(to: CGPoint(x: 15 + direction * (root + 3) + reach, y: 17.25 - lift))
            }
        }
        g.strokePath()
    }

    // The right claw is raised higher than the left.
    private static func drawClaw(_ g: CGContext, right: Bool) {
        let direction: CGFloat = right ? 1 : -1
        let x = 15 + 10.55 * direction
        let y: CGFloat = right ? 7.75 : 9.6
        g.setStrokeColor(feet)
        g.setLineWidth(1)
        g.setLineCap(.round)
        g.move(to: CGPoint(x: 15 + 7.5 * direction, y: 11.7))
        g.addLine(to: CGPoint(x: x, y: y + 1))
        g.strokePath()

        g.saveGState()
        g.translateBy(x: x, y: y)
        g.scaleBy(x: direction, y: 1)
        fillStroke(g) { p in
            p.move(to: CGPoint(x: -2.05, y: 0.85))
            p.addCurve(to: CGPoint(x: 1.15, y: -3.25), control1: CGPoint(x: -2.45, y: -1.7),
                       control2: CGPoint(x: -0.85, y: -3.1))
            p.addCurve(to: CGPoint(x: 0.75, y: -0.55), control1: CGPoint(x: 0.45, y: -2.15),
                       control2: CGPoint(x: 0, y: -1.1))
            p.addCurve(to: CGPoint(x: 2.7, y: -1.8), control1: CGPoint(x: 1.35, y: -0.63),
                       control2: CGPoint(x: 2.25, y: -1.5))
            p.addCurve(to: CGPoint(x: -2.05, y: 0.85), control1: CGPoint(x: 2.9, y: 1.6),
                       control2: CGPoint(x: -0.25, y: 3.45))
        }
        g.restoreGState()
    }

    private static func drawShell(_ g: CGContext) {
        fillStroke(g) { p in
            p.move(to: CGPoint(x: 7.1, y: 8.55))
            p.addCurve(to: CGPoint(x: 17.8, y: 6.8), control1: CGPoint(x: 8.7, y: 7.05),
                       control2: CGPoint(x: 13.2, y: 6.55))
            p.addCurve(to: CGPoint(x: 24.8, y: 10.4), control1: CGPoint(x: 20.7, y: 6.8),
                       control2: CGPoint(x: 23.3, y: 8.2))
            p.addCurve(to: CGPoint(x: 17, y: 15.65), control1: CGPoint(x: 24, y: 13.2),
                       control2: CGPoint(x: 21.15, y: 15.4))
            p.addCurve(to: CGPoint(x: 5.8, y: 11.4), control1: CGPoint(x: 11.4, y: 16),
                       control2: CGPoint(x: 7, y: 14.3))
            p.addLine(to: CGPoint(x: 7.1, y: 8.55))
        }
        // A crescent moon and a little star on the shell.
        g.setFillColor(detail)
        g.addLines(between: [CGPoint(x: 8.8, y: 10.4), CGPoint(x: 12.5, y: 8.85), CGPoint(x: 15.5, y: 8.85),
                             CGPoint(x: 12.95, y: 9.86), CGPoint(x: 11.45, y: 11.4), CGPoint(x: 11.3, y: 13.05)])
        g.closePath()
        g.fillPath(using: .evenOdd)
        g.fillEllipse(in: CGRect(x: 16.3, y: 9.05, width: 1.35, height: 1.35))
    }

    // Both eyes look right, at the cat.
    private static func drawEyes(_ g: CGContext, blink: CGFloat) {
        let open = 1 - 0.9 * min(max(blink, 0), 1)
        g.setLineWidth(0.7)
        g.setLineCap(.butt)
        for spot in [CGPoint(x: 12.6, y: 3.6), CGPoint(x: 17.8, y: 2.75)] {
            g.setStrokeColor(edge)
            g.move(to: CGPoint(x: spot.x - 0.75, y: 8))
            g.addLine(to: CGPoint(x: spot.x, y: spot.y + 0.65))
            g.strokePath()
            if open >= 0.28 {
                let ball = CGRect(x: spot.x - 1.95, y: spot.y - 1.85 * open, width: 3.9, height: 3.7 * open)
                g.setFillColor(eyeWhite)
                g.fillEllipse(in: ball)
                g.strokeEllipse(in: ball)
                g.setFillColor(pupil)
                g.fillEllipse(in: CGRect(x: spot.x + 0.05, y: spot.y - 0.92 * open, width: 1.5, height: 1.84 * open))
            } else {
                g.move(to: CGPoint(x: spot.x - 1.55, y: spot.y))
                g.addCurve(to: CGPoint(x: spot.x + 1.55, y: spot.y), control1: CGPoint(x: spot.x - 0.6, y: spot.y + 0.68),
                           control2: CGPoint(x: spot.x + 0.65, y: spot.y + 0.73))
                g.strokePath()
            }
        }
    }

    // The held breath: a bubble leaves the mouth, drifts up towards the eyes, strains, and bursts in a ring of rays.
    // The whole crab is already faded by the layer alpha, so these opacities leave it out.
    private static func drawBubble(_ g: CGContext, age: CGFloat, pop: CGFloat) {
        guard age > 0 else { return }
        let mouthX: CGFloat = 20.5, mouthY: CGFloat = 10.95
        let riseSeconds: CGFloat = 3.2
        let ease = { (t: CGFloat) in t * t * (3 - 2 * t) }
        let rise = min(1, age / riseSeconds)
        let lift = ease(rise)
        let swayEnvelope = sin(.pi * rise)
        let sway = 0.33 * sin(2.4 * .pi * rise) * swayEnvelope * swayEnvelope
        let drift = lift * (1.40 + lift * (5.65 - 5.05 * lift))
        let bob = ease(max(0, (rise - 0.57) / 0.43))
        let bobAngle = 2 * .pi * age / 2.7
        let strainTime = max(0, age - (riseSeconds - 0.35))
        let strain = tanh(strainTime / 2)
        let trembleX = strain * sin(2 * .pi * 3.6 * strainTime)
        let trembleY = strain * sin(2 * .pi * 4.5 * strainTime)
        let radius = 0.58 + 0.97 * tanh(age / 2.9) + 0.34 * strain * strain
        let scale = bubbleScale, line = 1 + 0.2 * (scale - 1)
        let x = mouthX + 0.36 + drift + sway + 0.10 * bob * sin(bobAngle) + 0.26 * trembleX
        let floatY = mouthY - 8.68 * lift + 0.12 * bob * cos(bobAngle) + 0.18 * trembleY
        // The bubble grows upwards from where the unscaled one would sit, so it rises over the crab's head.
        let restY = max(radius * (1 - 0.06 * trembleX) + 0.35, floatY)
        let radiusX = scale * radius * (1 + 0.06 * trembleX)
        let radiusY = scale * radius * (1 - 0.06 * trembleX)
        let y = restY - radiusY + radiusY / scale
        let opacity = min(1, age / 0.18)
        g.setLineCap(.round)

        if rise < 0.28 && pop == 0 {
            g.setStrokeColor(color(0x683D38, 215.0 / 255 * opacity * (1 - rise / 0.28)))
            g.setLineWidth(line * 0.52)
            g.move(to: CGPoint(x: mouthX - 1.3, y: mouthY + 0.08))
            g.addCurve(to: CGPoint(x: mouthX, y: mouthY), control1: CGPoint(x: mouthX - 0.86, y: mouthY + 0.48),
                       control2: CGPoint(x: mouthX - 0.39, y: mouthY + 0.47))
            g.strokePath()
        }

        if pop > 0 {
            let remaining = 1 - pop
            let snap = 1 - remaining * remaining * remaining
            let burstRadius = scale * radius * (1 + 0.25 * snap)
            let fade = opacity * (1 - pop * pop)
            let pulse = CGRect(x: x - burstRadius, y: y - burstRadius, width: 2 * burstRadius, height: 2 * burstRadius)
            // It bursts where it is: the skin and its rim vanish first, leaving a ring of rays that flies apart.
            let skin = max(0, 1 - pop / 0.2), rim = max(0, 1 - pop / 0.35)
            g.setFillColor(color(0xF1FFF9, 248.0 / 255 * opacity * skin * skin))
            g.fillEllipse(in: pulse)
            g.setStrokeColor(color(0x387780, opacity * rim * rim))
            g.setLineWidth(line * 0.76)
            g.strokeEllipse(in: pulse)

            let inner = burstRadius + 0.16 + 0.30 * pop
            let outer = inner + 0.92 + 0.38 * snap
            g.setStrokeColor(color(0x387780, 250.0 / 255 * fade))
            g.setLineWidth(line * 0.55)
            for i in 0..<8 {
                let angle = (CGFloat(i) + 0.5) * .pi / 4
                let d = CGPoint(x: cos(angle), y: sin(angle))
                g.move(to: CGPoint(x: x + d.x * inner, y: y + d.y * inner))
                g.addLine(to: CGPoint(x: x + d.x * outer, y: y + d.y * outer))
            }
            g.strokePath()
            return
        }
        let ball = CGRect(x: x - radiusX, y: y - radiusY, width: 2 * radiusX, height: 2 * radiusY)
        g.setFillColor(color(0xDDF5EF, 190.0 / 255 * opacity))
        g.fillEllipse(in: ball)
        g.setStrokeColor(color(0x4B797E, 234.0 / 255 * opacity))
        g.setLineWidth(line * 0.42)
        g.strokeEllipse(in: ball)
        g.setFillColor(color(0xFFFDF3, 248.0 / 255 * opacity))
        g.fillEllipse(in: CGRect(x: x - 0.59 * radiusX, y: y - 0.62 * radiusY, width: 0.70 * radiusX,
                                 height: 0.53 * radiusY))
    }
}

// The crab blinks every few seconds, but never while the cat has its eyes on it.
struct CrabBlink {
    private static let duration = 0.18
    private var random: AnyGenerator
    private var clock = 0.0
    private var next = 0.0

    init(random: any RandomNumberGenerator = SystemRandomNumberGenerator()) {
        self.random = AnyGenerator(base: random)
        next = Double.random(in: 2.5...6, using: &self.random)
    }

    mutating func advance(dt: Double, watched: Bool) -> CGFloat {
        clock += dt
        if watched {
            next = max(next, clock + 0.4)
            return 0
        }
        if clock >= next + Self.duration { next = clock + Double.random(in: 2.5...6, using: &random) }
        let phase = (clock - next) / Self.duration
        return phase > 0 && phase < 1 ? CGFloat(sin(.pi * phase)) : 0
    }
}
