/// Labels describe the current preview. Only the menu sets a preset.
/// A slider keeps its full range and previously saved intermediate values.
struct SizeGuide {
    let stops: [Double]
    let labels: [String]

    private init(_ stops: [Double], _ labels: [String] = ["Tiny", "Small", "Medium", "Large", "Huge"]) {
        precondition(stops.count == labels.count && stops.count > 1)
        self.stops = stops
        self.labels = labels
    }

    static let pet = SizeGuide([38, 60, 84, 108, 132])
    static let dot = SizeGuide([7, 9, 12, 15, 18])
    static let inner = SizeGuide([55, 65, 75, 80, 90])
    static let sight = SizeGuide([14, 20, 28, 40, 54])
    static let beam = SizeGuide([14, 17, 20, 26, 32])
    static let arrow = SizeGuide([20, 22, 24, 26, 28])
    static let ink = SizeGuide([1, 1.5, 2, 2.5, 3], ["Fine", "Light", "Medium", "Bold", "Heavy"])

    var range: ClosedRange<Double> { stops[0]...stops[stops.count - 1] }

    func index(for value: Double) -> Int {
        for i in 1..<stops.count where value < (stops[i - 1] + stops[i]) / 2 {
            return i - 1
        }
        return stops.count - 1
    }

    func label(_ value: Double) -> String { labels[index(for: value)] }
}
