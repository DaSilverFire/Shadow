import ShadowCore

extension PetTrim {
    /// The shared pieces fit the original pet even if it has another pet's gait.
    mutating func celebration(_ body: SCMesh, _ dog: Bool, _ crown: Bool, _ band: Bool,
                              _ year: Bool, _ cape: Bool, _ rocket: Bool, _ clock: Bool, _ bow: Bool) {
        guard crown || band || year || cape || rocket || clock || bow else { return }
        var mesh = body
        let choices = SCGalaItems(fireworks: crown ? 1 : 0, sparkler: band ? 1 : 0, year: year ? 1 : 0,
                                  confetti: cape ? 1 : 0, firework: rocket ? 1 : 0,
                                  clock: clock ? 1 : 0, tuxBow: bow ? 1 : 0)
        var piece = SCMemeMesh()
        guard let owner = sc_gala_make(&mesh, dog ? 1 : 0, choices, &piece) else { return }
        defer { sc_gala_free(owner) }
        let base = UInt32(vertices.count)
        vertices.append(contentsOf: UnsafeBufferPointer(start: piece.vertices, count: Int(piece.vertexCount)))
        indices.reserveCapacity(indices.count + Int(piece.indexCount))
        for i in 0..<Int(piece.indexCount) { indices.append(base + piece.indices[i]) }
    }
}
