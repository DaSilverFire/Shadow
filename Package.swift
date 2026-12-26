// swift-tools-version: 5.9
import PackageDescription

let package = Package(
    name: "Shadow",
    platforms: [.macOS(.v14)],
    products: [
        .library(name: "ShadowCore", targets: ["ShadowCore"]),
        .executable(name: "Shadow", targets: ["ShadowMac"])
    ],
    targets: [
        .target(name: "ShadowCore", publicHeadersPath: "include"),
        .executableTarget(name: "ShadowMac", dependencies: ["ShadowCore"]),
        .testTarget(name: "ShadowCoreTests", dependencies: ["ShadowCore"]),
        .testTarget(name: "ShadowMacTests", dependencies: ["ShadowMac", "ShadowCore"])
    ],
    cxxLanguageStandard: .cxx17
)
