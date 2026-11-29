import CoreGraphics

// Attention and hunt requests from a guest (encounters/CONTRACT.md, section 4), driven by test requests alone.
func guestTests() {
    let guest = CGPoint(x: -40, y: 60)
    let onGuest = { (pose: Pose) in hypot(pose.cursor.x - guest.x, pose.cursor.y - guest.y) < 2 }

    // A guest wakes the cat, which looks at it and shows hunt level 1 without bracing.
    do {
        var d = Driver(seed: 11)
        check(d.still(2).last!.alert == 0, "guest: starts asleep")
        d.animation.attendGuest(at: guest, level: 1)
        let pose = d.still(1.5).last!
        check(pose.alert > 0.99, "guest: wakes the cat, alert \(pose.alert)")
        check(onGuest(pose), "guest: looks at the guest, gaze \(pose.cursor)")
        check(pose.hunt > 0.99, "guest: level 1 shows the hunt, got \(pose.hunt)")
        check(pose.brace == 0, "guest: level 1 doesn't brace, got \(pose.brace)")
        check(d.animation.attentionOnGuest, "guest: attention is on the guest")
        check(!d.animation.bracedAtGuest, "guest: level 1 is not braced")
    }

    // Level 2 raises the brace; bracedAtGuest waits until it is fully shown. Release hands the cat back.
    do {
        var d = Driver(seed: 12)
        _ = d.jiggle(1)
        d.animation.attendGuest(at: guest, level: 2)
        let early = d.still(0.1).last!
        check(early.brace > 0 && early.brace < 1, "guest: brace is rising, got \(early.brace)")
        check(!d.animation.bracedAtGuest, "guest: not braced while the brace rises")
        // A guest startles the cat: the brace snaps up far faster than a hunt the player builds.
        let full = d.still(0.1).last!
        check(full.brace > 0.999, "guest: level 2 braces within a fifth of a second, got \(full.brace)")
        check(d.animation.bracedAtGuest, "guest: braced once the brace is fully shown")
        d.animation.releaseGuest()
        let released = d.still(2).last!
        check(!d.animation.attentionOnGuest && !d.animation.bracedAtGuest, "guest: release clears the results")
        check(released.hunt < 0.01 && released.brace < 0.01, "guest: release relaxes the hunt, got \(released.hunt)")
        check(hypot(released.cursor.x - d.cursor.x, released.cursor.y - d.cursor.y) < 2,
              "guest: release returns the gaze to the cursor, got \(released.cursor)")
    }

    // Ordinary movement doesn't take the cat; the level-1 shake does, slow movement keeps it, and a still mouse
    // gives it back.
    do {
        var d = Driver(seed: 13)
        _ = d.jiggle(1)
        d.animation.attendGuest(at: guest, level: 1)
        _ = d.jiggle(3)
        check(d.animation.attentionOnGuest && onGuest(d.still(0.1).last!), "guest: slow movement doesn't take the cat")
        _ = d.shake(0.6)
        check(!d.animation.attentionOnGuest, "guest: the hunt shake takes the cat")
        _ = d.jiggle(3)
        check(!d.animation.attentionOnGuest, "guest: slow movement keeps the cat after a shake")
        _ = d.still(1.0)
        check(!d.animation.attentionOnGuest, "guest: a brief stop doesn't return the cat yet")
        _ = d.still(1.0)
        check(d.animation.attentionOnGuest && onGuest(d.still(0.5).last!), "guest: a still mouse returns the cat")
    }

    // The real hunt builds from real input exactly as without a guest.
    do {
        func firstBrace(withGuest: Bool) -> Int? {
            var d = Driver(seed: 14)
            _ = d.jiggle(1)
            if withGuest { d.animation.attendGuest(at: guest, level: 1) }
            _ = d.still(1)
            return d.shake(4).firstIndex { $0.brace > 0.05 }
        }
        let plain = firstBrace(withGuest: false), guested = firstBrace(withGuest: true)
        check(plain != nil && plain == guested, "guest: real level 2 timing unchanged, \(String(describing: plain)) vs \(String(describing: guested))")
    }

    // Petting wins over the guest; afterwards the cat looks back.
    do {
        var d = Driver(seed: 15)
        _ = d.jiggle(1)
        d.animation.attendGuest(at: guest, level: 1)
        let stroked = d.stroke(6).last!
        check(stroked.squint > 0.5 && !d.animation.attentionOnGuest, "guest: petting takes the cat")
        _ = d.still(1)
        check(d.animation.attentionOnGuest, "guest: the cat looks back as soon as petting ends")
    }

    // A guest keeps the cat awake; once it leaves, the cat starts a fresh nap.
    do {
        var d = Driver(seed: 16)
        _ = d.jiggle(1)
        d.animation.attendGuest(at: guest, level: 1)
        check(d.still(20).allSatisfy { $0.alert > 0.99 }, "guest: keeps the cat awake")
        d.animation.releaseGuest()
        let after = d.still(1)
        check(after.last!.alert < 0.01, "guest: the cat sleeps once the guest leaves, alert \(after.last!.alert)")
        check(after.allSatisfy { $0.tailMotion > 0.9 }, "guest: the nap starts fresh, tail doesn't stop at once")
    }
}

// Doze and peek: a guest can ask the cat to look asleep, ignore ordinary movement, and crack its eyes open.
func dozeTests() {
    let guest = CGPoint(x: -40, y: 60)

    do {
        var d = Driver(seed: 21)
        _ = d.jiggle(1)
        d.animation.dozeForGuest(peekingAt: nil)
        let asleep = d.still(1.5).last!
        check(asleep.alert < 0.01 && !d.animation.catLooking, "doze: the cat falls asleep, alert \(asleep.alert)")
        check(d.jiggle(3).allSatisfy { $0.alert < 0.01 }, "doze: ordinary movement doesn't wake it")
        check(!d.animation.catLooking, "doze: not looking while asleep")

        d.animation.dozeForGuest(peekingAt: guest)
        let peeking = d.still(0.5).last!
        check(peeking.eyeOpen > 0.4 && peeking.alert < 0.01, "peek: eyes open, body asleep, eye \(peeking.eyeOpen)")
        check(d.animation.catLooking, "peek: looking")
        d.animation.dozeForGuest(peekingAt: nil)
        let closing = d.still(0.2).last!
        check(closing.eyeOpen > 0.18 && d.animation.catLooking, "peek: eyes close slowly, eye \(closing.eyeOpen)")
        let shut = d.still(1).last!
        check(shut.eyeOpen < 0.18 && !d.animation.catLooking, "peek: eyes shut again, eye \(shut.eyeOpen)")

        // A long peek holds perfectly still: no ear twitches, no dreams.
        d.animation.dozeForGuest(peekingAt: guest)
        check(d.still(40).dropFirst(30).allSatisfy { $0.earTwitch == 0 && $0.dreamCount == 0 },
              "peek: ears and dreams stay still while the cat watches")
    }

    // An early peek, while the tail is still settling, holds the tail where it is; the nap resumes after it.
    do {
        var d = Driver(seed: 23)
        _ = d.jiggle(1)
        d.animation.dozeForGuest(peekingAt: nil)
        _ = d.still(6)
        d.animation.dozeForGuest(peekingAt: guest)
        let frames = d.still(3)
        let first = frames.first!
        check(frames.allSatisfy { $0.swing == first.swing && $0.curl == first.curl && $0.tailMotion == first.tailMotion },
              "peek: the tail holds still, swing \(first.swing)...\(frames.last!.swing)")
        d.animation.dozeForGuest(peekingAt: nil)
        let after = d.still(0.1).last!
        check(abs(after.tailMotion - first.tailMotion) < 0.02, "peek: the nap carries on where it was, \(after.tailMotion)")
    }

    // The hunt shake still wakes the cat; once the mouse is still it dozes off again.
    do {
        var d = Driver(seed: 22)
        _ = d.jiggle(1)
        d.animation.dozeForGuest(peekingAt: nil)
        _ = d.still(1.5)
        _ = d.shake(0.6)
        check(d.still(0.1).last!.alert > 0.5 && d.animation.catLooking, "doze: the hunt shake wakes the cat")
        _ = d.still(2)
        check(d.still(1.5).last!.alert < 0.01 && !d.animation.catLooking, "doze: a still mouse lets it doze again")
    }

    // Taken into a level-2 brace and left alone, the cat eases out of the brace before it dozes off again.
    do {
        var d = Driver(seed: 24)
        _ = d.jiggle(1)
        d.animation.dozeForGuest(peekingAt: nil)
        _ = d.still(1.5)
        let shaken = d.shake(4)
        check((shaken.last?.brace ?? 0) > 0.9, "doze: the shake builds a brace, \(shaken.last?.brace ?? 0)")
        let calm = d.still(6)
        let pairs = zip(calm, calm.dropFirst())
        let drop = pairs.map { max($0.0.brace - $0.1.brace, $0.0.hunt - $0.1.hunt) }.max() ?? 0
        check(drop < 0.1, "doze: brace and hunt relax smoothly, largest frame drop \(drop)")
        let closing = calm.firstIndex { $0.alert < 0.99 } ?? calm.count
        check(calm[..<min(closing + 1, calm.count)].last.map { $0.brace < 0.01 && $0.hunt < 0.01 } ?? false,
              "doze: the brace is down before the eyes start to close")
        check(calm.last!.alert < 0.01, "doze: and the cat is asleep again")
    }

    // A guest's doze always shows every paw, however long it lasts and however often the cat dozes off again.
    do {
        for seed in UInt64(30)..<UInt64(40) {
            var d = Driver(seed: seed)
            _ = d.jiggle(1)
            d.animation.dozeForGuest(peekingAt: nil)
            var naps = d.still(15)
            d.animation.attendGuest(at: guest, level: 2)
            _ = d.still(2)
            d.animation.dozeForGuest(peekingAt: nil)
            naps += d.still(10)
            check(naps.allSatisfy { $0.pawTuckLeft == 0 && $0.pawTuckRight == 0 }, "doze: paws stay out, seed \(seed)")
        }
    }

    // Level 0: awake and watching the guest, without hunting.
    do {
        var d = Driver(seed: 24)
        _ = d.jiggle(1)
        d.animation.attendGuest(at: guest, level: 0)
        let pose = d.still(1).last!
        check(pose.alert > 0.99 && pose.hunt == 0 && d.animation.attentionOnGuest && hypot(pose.cursor.x - guest.x, pose.cursor.y - guest.y) < 2,
              "guest: level 0 watches without hunting")
    }

    // From a doze straight into the brace.
    do {
        var d = Driver(seed: 23)
        _ = d.jiggle(1)
        d.animation.dozeForGuest(peekingAt: nil)
        _ = d.still(1.5)
        d.animation.attendGuest(at: guest, level: 2)
        let pose = d.still(0.4).last!
        check(pose.alert > 0.99 && pose.brace > 0.999 && d.animation.bracedAtGuest, "doze: snaps awake into the brace")
    }
}
