import SwiftUI

// [SP-275] (T-0831): the celestial Ground drawn — the sky `scrivi_arcade_sky` computes, behind the Arcade's arches, and the light it
// casts on them. Drawn as SP-274's render study was ruled (user, 2026-12-09: "Looks right"); the astronomy is the core's.

/// One colour, mixed and scaled in plain RGB.
struct SkyRGB: Equatable {
    var r, g, b: Double
    func mix(_ o: SkyRGB, _ t: Double) -> SkyRGB {
        SkyRGB(r: r + (o.r - r) * t, g: g + (o.g - g) * t, b: b + (o.b - b) * t).clamped
    }
    func scaled(_ k: Double) -> SkyRGB { SkyRGB(r: r * k, g: g * k, b: b * k).clamped }
    func times(_ o: SkyRGB) -> SkyRGB { SkyRGB(r: r * o.r, g: g * o.g, b: b * o.b) }
    var clamped: SkyRGB { SkyRGB(r: min(1, max(0, r)), g: min(1, max(0, g)), b: min(1, max(0, b))) }
    var color: Color { Color(red: r, green: g, blue: b) }
    static let white = SkyRGB(r: 1, g: 1, b: 1), black = SkyRGB(r: 0, g: 0, b: 0)
}

/// Settings ▸ Arcade ▸ Sky (Q7, Q8): per device, as the Arcade's other settings.
enum ArcadeSkySettings {
    nonisolated static let referenceKey = "scrivi.arcade.sky.reference.v1"   // JSON of `ArcadeSkyReference`; "" — simplified
    nonisolated static let placeNameKey = "scrivi.arcade.sky.place.v1"       // the chosen place's name; "" — coordinates
    nonisolated static let prominenceKey = "scrivi.arcade.sky.prominence.v1"
    nonisolated static let illuminationKey = "scrivi.arcade.sky.illumination.v1"
    nonisolated static let shadowKey = "scrivi.arcade.sky.shadow.v1"
    nonisolated static let constellationsKey = "scrivi.arcade.sky.constellations.v1"

    enum Prominence: String, CaseIterable, Identifiable {
        case subtle, normal, vivid
        var id: String { rawValue }
        var name: String { rawValue.capitalized }
        /// Q8: the painted bodies' scale, and the sky's saturation.
        var scale: Double { switch self { case .subtle: 0.75; case .normal: 1; case .vivid: 1.25 } }
        var saturation: Double { switch self { case .subtle: 0.8; case .normal: 1; case .vivid: 1.2 } }
    }
    enum Strength: String, CaseIterable, Identifiable {
        case off, low, normal, high
        var id: String { rawValue }
        var name: String { rawValue.capitalized }
    }
    /// Q8: how far the light colours the stone and ground, and how dark the shadows.
    static func illumination(_ s: Strength) -> Double { switch s { case .off: 0; case .low: 0.5; case .normal: 1; case .high: 1.25 } }
    static func shadow(_ s: Strength) -> Double { switch s { case .off: 0; case .low: 0.5; case .normal: 1; case .high: 1.5 } }

    static var reference: ArcadeSkyReference? {
        guard let s = UserDefaults.standard.string(forKey: referenceKey), let d = s.data(using: .utf8) else { return nil }
        return try? JSONDecoder().decode(ArcadeSkyReference.self, from: d)
    }
    static func store(_ reference: ArcadeSkyReference?, placeName: String = "") {
        let json = reference.flatMap { try? JSONEncoder().encode($0) }.map { String(decoding: $0, as: UTF8.self) } ?? ""
        UserDefaults.standard.set(json, forKey: referenceKey)
        UserDefaults.standard.set(reference == nil ? "" : placeName, forKey: placeNameKey)
    }
}

/// The view's frame (Q3), as the core places what is drawn (SP-291 Q2): `x` −0.5…0.5 of the width from the centre, `y` 0 at
/// the horizon, 1 at the zenith; the horizon at `horizon` of the height.
struct SkyFrame {
    let size: CGSize
    var horizon = 0.9
    var horizonY: CGFloat { size.height * horizon }
    static func inView(_ x: Double?) -> Bool { abs(x ?? 1) < 0.5 }
    func point(_ x: Double?, _ y: Double?) -> CGPoint {
        CGPoint(x: size.width / 2 + CGFloat(x ?? 0) * size.width, y: horizonY - CGFloat(y ?? 0) * horizonY)
    }
}

/// The key light's effect on everything in front of the sky (Q4, Q5, Q8): the stone, the shadows, the covers, the Weave.
struct ArcadeLighting: Equatable {
    var colour = SkyRGB.white
    var level = 1.0
    /// −1 the light from the left … +1 from the right.
    var side = 0.0
    var stoneLit = ArcadeLighting.stone, stoneShade = ArcadeLighting.stone, edge = ArcadeLighting.stone.scaled(0.7)
    var shadowOffset = CGSize.zero, shadowOpacity = 0.0
    var cover = SkyRGB.white, weave = SkyRGB.white
    /// Q5: the Weave's palette follows the sky's brightness, not the theme.
    var skyDark = false
    /// Q8: Illumination Strength's factor.
    var illumination = 0.0

    static let stone = SkyRGB(r: 0.80, g: 0.77, b: 0.70)
    /// The ground below the horizon, lit by the key light.
    var earth: SkyRGB {
        let base = SkyRGB(r: 0.46, g: 0.42, b: 0.36)
        return base.mix(base.times(colour).scaled(level), illumination)
    }

    init() {}
    /// SP-291 Q2: the core's (`scrivi_arcade_sky`'s `scene.lighting`), normative for every renderer.
    init(_ l: ArcadeSky.Scene.Lighting) {
        func rgb(_ c: [Double]) -> SkyRGB { SkyRGB(r: c[0], g: c[1], b: c[2]) }
        colour = rgb(l.colour); level = l.level; side = l.side; illumination = l.illumination
        stoneLit = rgb(l.stoneLit); stoneShade = rgb(l.stoneShade); edge = rgb(l.edge)
        shadowOffset = CGSize(width: l.shadowOffset.dx, height: l.shadowOffset.dy); shadowOpacity = l.shadowOpacity
        cover = rgb(l.cover); weave = rgb(l.weave); skyDark = l.skyDark
    }
}

/// The sky painted: its washes, the glow about a low Sun, stars, constellation lines, the bodies, the lit horizon.
enum SkyPainter {
    /// The sky's two washes by the Sun's height: (altitude, zenith, horizon).
    static let washes: [(Double, SkyRGB, SkyRGB)] = [
        (-20, SkyRGB(r: 0.03, g: 0.04, b: 0.10), SkyRGB(r: 0.06, g: 0.07, b: 0.14)),
        (-14, SkyRGB(r: 0.05, g: 0.07, b: 0.17), SkyRGB(r: 0.12, g: 0.13, b: 0.25)),
        (-8, SkyRGB(r: 0.10, g: 0.14, b: 0.30), SkyRGB(r: 0.36, g: 0.30, b: 0.45)),
        (-4, SkyRGB(r: 0.18, g: 0.24, b: 0.45), SkyRGB(r: 0.85, g: 0.52, b: 0.45)),
        (0, SkyRGB(r: 0.32, g: 0.42, b: 0.65), SkyRGB(r: 0.98, g: 0.68, b: 0.45)),
        (5, SkyRGB(r: 0.42, g: 0.60, b: 0.85), SkyRGB(r: 0.98, g: 0.85, b: 0.66)),
        (20, SkyRGB(r: 0.36, g: 0.58, b: 0.86), SkyRGB(r: 0.74, g: 0.85, b: 0.95))]
    static func wash(_ alt: Double) -> (SkyRGB, SkyRGB) {
        guard let hi = washes.firstIndex(where: { $0.0 >= alt }) else { return (washes.last!.1, washes.last!.2) }
        if hi == 0 { return (washes[0].1, washes[0].2) }
        let a = washes[hi - 1], b = washes[hi], t = (alt - a.0) / (b.0 - a.0)
        return (a.1.mix(b.1, t), a.2.mix(b.2, t))
    }
    static let gold = SkyRGB(r: 0.86, g: 0.68, b: 0.30), silver = SkyRGB(r: 0.88, g: 0.89, b: 0.93)

    /// How bright the stars are (0 by day): they fade in below civil twilight, and pale under a bright Moon.
    static func starAlpha(_ sky: ArcadeSky) -> Double {
        let sunAlt = sky.bodies.filter { $0.kind == "sun" }.map(\.altitude).max() ?? -30
        return max(0, min(1, (-sunAlt - 5) / 8)) * (1 - 0.6 * moonGlow(sky))
    }
    static func moonGlow(_ sky: ArcadeSky) -> Double {
        sky.bodies.filter { $0.kind == "moon" && $0.altitude > 0 }.map { $0.illuminatedFraction * min(1, $0.altitude / 15) }.max() ?? 0
    }

    /// `twinkle`: seconds of the slow drift, or nil when still (Rest, Reduce Motion).
    static func draw(_ sky: ArcadeSky, lighting: ArcadeLighting, prominence: Double, constellations: Bool,
                     twinkle: Double?, size: CGSize, in ctx: inout GraphicsContext) {
        let f = SkyFrame(size: size, horizon: sky.scene?.view.horizon ?? 0.9), horizonY = f.horizonY
        let suns = sky.bodies.filter { $0.kind == "sun" }, moons = sky.bodies.filter { $0.kind == "moon" }
        let sunAlt = suns.map(\.altitude).max() ?? -30
        var (zenith, horizon) = wash(sunAlt)
        let glow = moonGlow(sky), night = max(0, min(1, (-sunAlt - 4) / 10))
        zenith = zenith.mix(SkyRGB(r: 0.14, g: 0.20, b: 0.34), 0.35 * glow * night)
        horizon = horizon.mix(SkyRGB(r: 0.20, g: 0.26, b: 0.40), 0.35 * glow * night)
        ctx.fill(Path(CGRect(x: 0, y: 0, width: size.width, height: horizonY)),
                 with: .linearGradient(Gradient(colors: [zenith.color, horizon.color]), startPoint: .zero, endPoint: CGPoint(x: 0, y: horizonY)))
        // Glow about a Sun near or over the horizon; outside the view, its glow alone, at the edge.
        for s in suns where s.altitude > -12 {
            var p = f.point(s.x, max(s.y ?? 0, -2.0 / 90))
            p.x = min(size.width, max(0, p.x))
            let r = max(size.width, size.height) * 0.35
            let strength = 0.55 * (1 - max(0, min(1, s.altitude / 40))) * min(1, (s.altitude + 12) / 10)
            ctx.fill(Path(ellipseIn: CGRect(x: p.x - r, y: p.y - r, width: 2 * r, height: 2 * r)),
                     with: .radialGradient(Gradient(colors: [Color(red: 1, green: 0.78, blue: 0.5).opacity(strength), .clear]),
                                           center: p, startRadius: 0, endRadius: r))
        }
        let alpha = starAlpha(sky)
        if alpha > 0 {
            if constellations, let lines = sky.constellations {
                for c in lines {
                    var path = Path(), pen = false
                    let xy = c.xy ?? []
                    for i in stride(from: 0, to: min(c.points.count, xy.count) - 1, by: 2) {
                        let p = f.point(xy[i], xy[i + 1])
                        if c.points[i] > 0, SkyFrame.inView(xy[i]) {
                            if pen { path.addLine(to: p) } else { path.move(to: p) }; pen = true
                        } else { pen = false }
                    }
                    ctx.stroke(path, with: .color(gold.color.opacity(0.35 * alpha)), lineWidth: 0.6)
                }
            }
            for (i, st) in (sky.stars ?? []).enumerated() where SkyFrame.inView(st.x) {
                let p = f.point(st.x, st.y), r = CGFloat(max(0.6, 2.6 - 0.45 * st.magnitude))
                let tint = st.colour > 1.0 ? SkyRGB(r: 1, g: 0.85, b: 0.7) : st.colour < 0.2 ? SkyRGB(r: 0.85, g: 0.9, b: 1) : SkyRGB(r: 1, g: 0.95, b: 0.82)
                // Q6: a slow, slight drift on a few stars — the sky's only ambient motion.
                var drift = 1.0
                if let t = twinkle, i % 7 == 0 { drift = 1 - 0.3 * (0.5 + 0.5 * sin(t * 0.6 + Double(i))) }
                var spark = Path()
                spark.move(to: CGPoint(x: p.x, y: p.y - 2.2 * r)); spark.addLine(to: CGPoint(x: p.x + 0.45 * r, y: p.y))
                spark.addLine(to: CGPoint(x: p.x, y: p.y + 2.2 * r)); spark.addLine(to: CGPoint(x: p.x - 0.45 * r, y: p.y))
                spark.closeSubpath()
                spark.move(to: CGPoint(x: p.x - 2.2 * r, y: p.y)); spark.addLine(to: CGPoint(x: p.x, y: p.y + 0.45 * r))
                spark.addLine(to: CGPoint(x: p.x + 2.2 * r, y: p.y)); spark.addLine(to: CGPoint(x: p.x, y: p.y - 0.45 * r))
                spark.closeSubpath()
                ctx.fill(spark, with: .color(tint.color.opacity(alpha * drift * min(1, 1.6 - 0.25 * st.magnitude))))
            }
        }
        // The bodies, painted larger than life (a writer's sky, not a planetarium), their size whatever the aspect.
        let base = min(size.width, size.height) / 24 * prominence
        for m in moons where m.altitude > -2 && SkyFrame.inView(m.x) {
            let p = f.point(m.x, m.y), r = base * 0.8 * CGFloat(max(0.6, min(1.6, m.angularDiameter / 0.52)))
            var inner = ctx
            inner.translateBy(x: p.x, y: p.y)
            inner.rotate(by: .degrees(m.brightLimbAngle - 90))   // +x → the lit limb
            let disc = Path(ellipseIn: CGRect(x: -r, y: -r, width: 2 * r, height: 2 * r))
            inner.fill(disc, with: .color(silver.mix(zenith, 0.75).color.opacity(0.55 * night)))   // earthshine: by night only
            let k = m.illuminatedFraction, w = r * CGFloat(abs(1 - 2 * k))
            var lit = Path()
            lit.addArc(center: .zero, radius: r, startAngle: .degrees(-90), endAngle: .degrees(90), clockwise: false)
            lit.addArc(center: .zero, radius: 1, startAngle: .degrees(90), endAngle: .degrees(-90), clockwise: k < 0.5,
                       transform: CGAffineTransform(scaleX: max(w, 0.01), y: r))
            lit.closeSubpath()
            inner.fill(lit, with: .linearGradient(Gradient(colors: [silver.color, SkyRGB(r: 0.78, g: 0.8, b: 0.86).color]),
                                                  startPoint: CGPoint(x: r, y: -r), endPoint: CGPoint(x: -r, y: r)))
            inner.clip(to: lit)
            for (dx, dy, mr) in [(0.25, -0.3, 0.28), (-0.15, 0.1, 0.22), (0.35, 0.25, 0.16), (-0.35, -0.35, 0.12)] as [(CGFloat, CGFloat, CGFloat)] {
                inner.fill(Path(ellipseIn: CGRect(x: (dx - mr) * r, y: (dy - mr) * r, width: 2 * mr * r, height: 2 * mr * r)),
                           with: .color(Color(white: 0.55).opacity(0.22)))   // faint maria
            }
            ctx.stroke(Path(ellipseIn: CGRect(x: p.x - r, y: p.y - r, width: 2 * r, height: 2 * r)),
                       with: .color(silver.color.opacity(0.35 * night)), lineWidth: 0.6)
        }
        for s in suns where s.altitude > -2 && SkyFrame.inView(s.x) {
            let p = f.point(s.x, s.y), r = base * CGFloat(max(0.6, min(1.4, s.angularDiameter / 0.53)))
            var rays = Path()
            for i in 0..<24 {
                let a = Double(i) / 24 * 2 * .pi, long = i % 2 == 0
                let r0 = r * 1.15, r1 = r * (long ? 1.75 : 1.45)
                rays.move(to: CGPoint(x: p.x + r0 * CGFloat(cos(a)), y: p.y + r0 * CGFloat(sin(a))))
                rays.addLine(to: CGPoint(x: p.x + r1 * CGFloat(cos(a)), y: p.y + r1 * CGFloat(sin(a))))
            }
            ctx.stroke(rays, with: .color(gold.color.opacity(0.85)), lineWidth: max(0.8, r * 0.06))
            ctx.fill(Path(ellipseIn: CGRect(x: p.x - r, y: p.y - r, width: 2 * r, height: 2 * r)),
                     with: .radialGradient(Gradient(colors: [Color(red: 1, green: 0.93, blue: 0.62), gold.color,
                                                             Color(red: 0.72, green: 0.52, blue: 0.2)]),
                                           center: CGPoint(x: p.x - r * 0.3, y: p.y - r * 0.3), startRadius: 0, endRadius: r * 1.2))
            ctx.stroke(Path(ellipseIn: CGRect(x: p.x - r, y: p.y - r, width: 2 * r, height: 2 * r)),
                       with: .color(SkyRGB(r: 0.55, g: 0.38, b: 0.12).color), lineWidth: max(0.8, r * 0.05))
        }
        // Q2: the low horizon, lit by the key light; fixed, as the sky.
        let ground = lighting.earth
        ctx.fill(Path(CGRect(x: 0, y: horizonY, width: size.width, height: size.height - horizonY)),
                 with: .linearGradient(Gradient(colors: [ground.color, ground.scaled(0.8).color]),
                                       startPoint: CGPoint(x: 0, y: horizonY), endPoint: CGPoint(x: 0, y: size.height)))
    }
}

/// The sky as the Arcade's Ground (Q2, Q6): fixed behind the scrolling arches. A one-second crossfade between the minute's states;
/// a slow twinkle at night. Rest and Reduce Motion still both — the sky still follows the clock.
struct ArcadeSkyLayer: View {
    @Environment(AppEnvironment.self) private var env
    @Environment(\.accessibilityReduceMotion) private var reduceMotion
    @Environment(\.scenePhase) private var scenePhase
    @AppStorage(ArcadeModel.restKey) private var resting = false
    @AppStorage(ArcadeSkySettings.prominenceKey) private var prominence = ArcadeSkySettings.Prominence.normal.rawValue
    @AppStorage(ArcadeSkySettings.constellationsKey) private var constellations = false
    @AppStorage(ArcadeSkySettings.referenceKey) private var reference = ""
    @AppStorage(ArcadeSkySettings.illuminationKey) private var illumination = ArcadeSkySettings.Strength.normal.rawValue
    @AppStorage(ArcadeSkySettings.shadowKey) private var shadow = ArcadeSkySettings.Strength.normal.rawValue
    @State private var windowVisible = true

    /// Seen: the scene active and its window not covered (as the Hall's and the Keep's Grounds).
    private var seen: Bool { scenePhase == .active && windowVisible }
    private var still: Bool { resting || reduceMotion }

    var body: some View {
        let arcade = env.arcade
        let p = ArcadeSkySettings.Prominence(rawValue: prominence) ?? .normal
        ZStack {
            if let sky = arcade.sky {
                let twinkles = !still && seen && SkyPainter.starAlpha(sky) > 0
                TimelineView(.animation(minimumInterval: 0.1, paused: !twinkles)) { tl in
                    Canvas { ctx, size in
                        SkyPainter.draw(sky, lighting: arcade.skyLighting, prominence: p.scale,
                                        constellations: constellations, twinkle: twinkles ? tl.date.timeIntervalSinceReferenceDate : nil,
                                        size: size, in: &ctx)
                    }
                }
                .saturation(p.saturation)
                .id(arcade.skyGeneration)
                .transition(.opacity)
                .accessibilityElement()
                .accessibilityLabel(sky.scene?.description ?? "")
            } else {
                Rectangle().fill(Destination.surface).accessibilityHidden(true)
            }
        }
        .animation(still ? nil : .easeInOut(duration: 1), value: arcade.skyGeneration)
        // Q6: asked once a minute while seen, on appearing, on wake and on Resume; never while hidden.
        #if os(macOS)
        .background(WindowOcclusion(visible: $windowVisible))
        #endif
        .task(id: "\(seen)|\(reference)|\(constellations)|\(illumination)|\(shadow)|\(arcade.arrivalDecided)") {
            guard seen, arcade.arrivalDecided else { return }   // SP-280: the first showing's rise comes first
            while !Task.isCancelled {
                arcade.refreshSky()
                try? await Task.sleep(for: .seconds(60))
            }
        }
    }
}

/// Q7: Geographic Reference — none (the simplified sky, the default), a place from the tz database's cities, or coordinates.
/// The device's own zone is offered in one click, never assumed.
struct ArcadeSkyReferencePicker: View {
    enum Mode: String, CaseIterable, Identifiable {
        case none, place, coordinates
        var id: String { rawValue }
        var name: String { switch self { case .none: "None — Simplified"; case .place: "A Place"; case .coordinates: "Coordinates" } }
    }
    @Environment(AppEnvironment.self) private var env
    @AppStorage(ArcadeSkySettings.referenceKey) private var stored = ""
    @AppStorage(ArcadeSkySettings.placeNameKey) private var placeName = ""
    @State private var mode: Mode = .none
    @State private var query = ""
    @State private var latitude = ""
    @State private var longitude = ""

    private var reference: ArcadeSkyReference? { ArcadeSkySettings.reference }
    /// The tz database's principal city for the device's zone, if it has one.
    private var localPlace: ArcadeSkyPlace? {
        let zone = TimeZone.current.identifier
        let city = zone.split(separator: "/").last.map { $0.replacingOccurrences(of: "_", with: " ") } ?? zone
        return (try? env.engine.arcadeSkyPlaces(query: city))?.first { $0.zone == zone }
    }
    /// Refused outside ±90°, ±180° (the core refuses them too).
    static func coordinates(_ lat: String, _ lon: String) -> ArcadeSkyReference? {
        guard let a = Double(lat.trimmingCharacters(in: .whitespaces)), let o = Double(lon.trimmingCharacters(in: .whitespaces)),
              abs(a) <= 90, abs(o) <= 180 else { return nil }
        return ArcadeSkyReference(latitude: a, longitude: o)
    }

    var body: some View {
        Picker("Geographic Reference", selection: Binding(get: { mode }, set: { m in
            mode = m
            if m == .none { ArcadeSkySettings.store(nil) }
        })) {
            ForEach(Mode.allCases) { Text($0.name).tag($0) }
        }
        .onAppear {
            mode = reference == nil ? .none : placeName.isEmpty ? .coordinates : .place
            if let r = reference, placeName.isEmpty { latitude = String(r.latitude); longitude = String(r.longitude) }
        }
        .onChange(of: stored) { if stored.isEmpty { mode = .none; latitude = ""; longitude = "" } }   // Restore Defaults
        switch mode {
        case .none:
            Text("Simplified: sunrise 06:00, sunset 18:00, the Moon's real phase.").font(.caption).foregroundStyle(.secondary)
            if let local = localPlace {
                Button("Use \(local.name)") { ArcadeSkySettings.store(local.reference, placeName: local.name); mode = .place }
            }
        case .place:
            if !placeName.isEmpty { LabeledContent("Place", value: placeName) }
            TextField("Search Cities", text: $query)
            if !query.isEmpty {
                ForEach((try? env.engine.arcadeSkyPlaces(query: query).prefix(8)).map(Array.init) ?? []) { place in
                    Button("\(place.name) — \(place.zone)") {
                        ArcadeSkySettings.store(place.reference, placeName: place.name)
                        query = ""
                    }
                }
            }
        case .coordinates:
            TextField("Latitude (−90 to 90)", text: $latitude)
            TextField("Longitude (−180 to 180)", text: $longitude)
            let r = Self.coordinates(latitude, longitude)
            Button("Use These Coordinates") { ArcadeSkySettings.store(r) }.disabled(r == nil)
            if r == nil, !(latitude.isEmpty && longitude.isEmpty) {
                Text("Latitude runs from −90 to 90, longitude from −180 to 180.").font(.caption).foregroundStyle(.secondary)
            }
        }
    }
}

