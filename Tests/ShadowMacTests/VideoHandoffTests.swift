import XCTest
@testable import ShadowMac

/// Synthetic WindowServer geometry and process identities only.
final class VideoHandoffTests: XCTestCase {
    typealias Window = ScreenPlan.Window
    private let laptop = CGRect(x: 0, y: 0, width: 1512, height: 982)
    private let monitor = CGRect(x: 1512, y: 0, width: 1920, height: 1080)
    private let movie = Window(id: 42, owner: 22, layer: 0, frame: CGRect(x: 0, y: 37, width: 1512, height: 945))

    private func scan(_ rows: [Window], _ state: inout FullscreenVideo.Presentation,
                      front: pid_t, presenting: Bool = false) -> [Int] {
        state.foreground = front
        state.presenting = presenting ? front : nil
        let screens = [laptop, monitor]
        let hits = FullscreenVideo.candidates(rows, screens: screens, topInsets: [37, 0],
            presentation: state, sameApp: { $0 == $1 || ($0 == 24 && $1 == 22) },
            matches: { $0 == 22 || $0 == 24 || $0 == 77 })
        state.update(hits.map { .init(surface: $0, report: .playing) }, rows: rows, screens: screens)
        return hits.map(\.display)
    }

    func testMovieSurvivesFocusChangeButNotExit() {
        var state = FullscreenVideo.Presentation()
        XCTAssertEqual(scan([movie], &state, front: 88), [])
        XCTAssertEqual(scan([movie], &state, front: 22, presenting: true), [0])
        for other: pid_t in [0, 88, 88, 88] {
            XCTAssertEqual(scan([movie], &state, front: other), [0])
        }
        XCTAssertEqual(scan([movie], &state, front: 22), [])
        XCTAssertEqual(scan([movie], &state, front: 88), [])
    }

    func testOcclusionAndReplacementDoNotInheritPresentation() {
        var state = FullscreenVideo.Presentation()
        let replacement = Window(id: 43, owner: 22, layer: 0, frame: movie.frame)
        let blocker = Window(id: 44, owner: 88, layer: 0, frame: movie.frame)
        let moved = Window(id: 42, owner: 22, layer: 0, frame: movie.frame.insetBy(dx: 16, dy: 20))
        let reused = Window(id: 42, owner: 77, layer: 0, frame: movie.frame)
        for rows in [[replacement], [blocker, movie], [moved], [reused], []] {
            XCTAssertEqual(scan([movie], &state, front: 22, presenting: true), [0])
            XCTAssertEqual(scan(rows, &state, front: 88), [])
            XCTAssertEqual(scan([movie], &state, front: 88), [])
        }
    }

    func testSameBrowserOnBothDisplays() {
        var state = FullscreenVideo.Presentation()
        let external = Window(id: 43, owner: 22, layer: 0, frame: monitor)
        let other = Window(id: 45, owner: 77, layer: 0, frame: monitor)
        let raised = Window(id: 44, owner: 22, layer: 1, frame: movie.frame)
        XCTAssertEqual(scan([external, movie], &state, front: 22, presenting: true), [1])
        XCTAssertEqual(scan([raised, external], &state, front: 22, presenting: true), [0, 1])
        XCTAssertEqual(scan([movie, other], &state, front: 22, presenting: true), [0, 1])
        XCTAssertEqual(scan([external, movie], &state, front: 22, presenting: true), [1])
        XCTAssertEqual(scan([movie], &state, front: 88), [])
    }

    func testHelperMustBelongToThePresenter() {
        XCTAssertTrue(FullscreenVideo.helper("com.brave.Browser.helper.renderer", of: "com.brave.browser"))
        XCTAssertFalse(FullscreenVideo.helper("com.brave.Browser.helperExtra", of: "com.brave.browser"))
        XCTAssertFalse(FullscreenVideo.helper("com.google.Chrome.helper", of: "com.brave.browser"))
        XCTAssertFalse(FullscreenVideo.helper("com.google.Chrome.app.other", of: "com.google.chrome"))
        var state = FullscreenVideo.Presentation()
        let helper = Window(id: 45, owner: 24, layer: 0, frame: movie.frame)
        XCTAssertEqual(scan([helper], &state, front: 88, presenting: true), [])
        XCTAssertEqual(scan([helper], &state, front: 22, presenting: true), [0])
        XCTAssertEqual(scan([helper], &state, front: 88), [0])
        XCTAssertEqual(scan([helper], &state, front: 22), [])
    }
}
