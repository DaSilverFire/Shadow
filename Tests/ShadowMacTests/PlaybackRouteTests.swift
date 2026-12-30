import XCTest
@testable import ShadowMac

final class PlaybackRouteTests: XCTestCase {
    @MainActor func testMusicTracksVisibilityAndPreferenceOnEveryRefresh() {
        for reason: Suspension in [.active, .game, .ownCursor, .fullscreen, .video, .disabled, .screen] {
            for enabled in [true,false] {
                for solo in [true,false] {
                    for watching in [true,false] {
                        let expected = enabled && !solo && (reason == .active ||
                            (watching && [.game,.ownCursor,.fullscreen,.video].contains(reason)))
                        XCTAssertEqual(Desktop.canHearMusic(enabled:enabled, solo:solo, reason:reason, watching:watching),
                                       expected, "reason = \(reason), watching = \(watching), music = \(enabled)")
                    }
                }
            }
        }
        // Same seat and app across settings changes. No app swap or new
        // window notification should be required to turn music off.
        XCTAssertEqual([true,false,true].map {
            Desktop.canHearMusic(enabled:$0,solo:false,reason:.game,watching:true)
        },[true,false,true])
    }
}
