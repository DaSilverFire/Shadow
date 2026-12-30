import XCTest
@testable import ShadowMac

final class BeatSourceTests: XCTestCase {
    func testOnlyChosenBrowserOrItsHelpers() {
        let root = "/Applications/Brave Browser.app"
        let helper = "/Contents/Frameworks/Brave Browser Helper.app/Contents/MacOS/Brave Browser Helper"
        let web = "/System/Library/Frameworks/WebKit.framework/XPCServices/com.apple.WebKit.GPU.xpc/Contents/MacOS/com.apple.WebKit.GPU"
        func allowed(_ pid: pid_t, _ file: String?, _ parent: pid_t?, bill: String? = nil) -> Bool {
            BeatSource.belongs(pid:pid, roots:[570], packages:[root], executable:file, attributedID:bill,
                               selectedID:"com.brave.Browser", parent:{ $0 == pid ? parent : nil })
        }
        XCTAssertTrue(allowed(570, nil, nil))
        XCTAssertTrue(allowed(581, root + helper, nil))
        XCTAssertFalse(allowed(583, root + ".disabled" + helper, 570))
        XCTAssertFalse(allowed(581, "/Applications/Other.app" + helper, 570))
        XCTAssertFalse(allowed(580, nil, 570))
        XCTAssertTrue(allowed(580, web, 570))
        XCTAssertFalse(allowed(580, web, 579))
        XCTAssertFalse(allowed(580, web, 580))
        XCTAssertTrue(allowed(580, web, 1, bill:"com.brave.Browser"))
        XCTAssertFalse(allowed(580, web, 1, bill:"com.apple.WebKit.GPU"))
        XCTAssertFalse(allowed(580, web, 1, bill:"com.apple.Safari"))
        XCTAssertFalse(allowed(581, "/Other" + helper, 1, bill:"com.brave.Browser"))
    }

    func testHelperInsideSymlinkedApplication() throws {
        let base = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        let physical = base.appendingPathComponent("Actual.app")
        let alias = base.appendingPathComponent("Player.app")
        try FileManager.default.createDirectory(at:physical, withIntermediateDirectories:true)
        defer { try? FileManager.default.removeItem(at:base) }
        try FileManager.default.createSymbolicLink(at:alias, withDestinationURL:physical)
        let package = try XCTUnwrap(BeatSource.packagePath(alias))
        XCTAssertEqual(package,BeatSource.packagePath(physical))
        XCTAssertFalse(package.hasPrefix("/var/"))
        XCTAssertTrue(BeatSource.belongs(pid:82,roots:[71],packages:[package],
                                      executable:package+"/Contents/Helpers/Pulse",parent:{_ in nil}))
        XCTAssertNil(BeatSource.packagePath(base))
    }

    func testLegacyGameSelectionNeverOptsInAPlayer() throws {
        let data=Data(#"{"games":{"org.example.test":"Example"},"automatic":true,"tempo":123,"detection":{"org.example.test":false}}"#.utf8)
        var saved=try JSONDecoder().decode(GameRhythm.self, from:data)
        XCTAssertNil(saved.player)
        XCTAssertNil(saved.playerAutomatic)
        XCTAssertFalse(saved.mode(for:"org.example.test").automatic)
        saved.player=FollowedApp(id:"com.brave.Browser",name:"Brave")
        for automatic in [true,false] {
            saved.playerAutomatic=automatic
            let next=try JSONDecoder().decode(GameRhythm.self,from:JSONEncoder().encode(saved))
            XCTAssertEqual(next,saved)
            XCTAssertFalse(next.mode(for:"org.example.test").automatic)
        }
    }

    func testMaximizedBrowserBelowCameraDoesNotHidePet() {
        let screen=CGRect(x:0,y:0,width:1800,height:1169)
        let normal=ScreenPlan.Window(id:12,owner:51,layer:0,frame:CGRect(x:0,y:39,width:1800,height:1130))
        let lower=ScreenPlan.Window(id:13,owner:52,layer:0,frame:screen)
        func visible(_ owner:pid_t?) -> [FullscreenVideo.Surface] {
            FullscreenVideo.candidates([normal,lower],screens:[screen],topInsets:[38],
                                       presenting:owner,matches:{ _ in true })
        }
        XCTAssertTrue(visible(nil).isEmpty)
        XCTAssertTrue(visible(52).isEmpty)
        XCTAssertEqual(visible(51).map { $0.window },[12])
        XCTAssertEqual(FullscreenVideo.candidates([lower],screens:[screen],topInsets:[38],
                                                  matches:{ _ in true }).count,1)
    }

    func testFullscreenPlayersAtDifferentWindowLevels() {
        let surface=CGRect(x:-1800,y:240,width:1800,height:1169)
        let window=CGRect(x:-1800,y:278,width:1800,height:1131)
        let browsers=BrowserApps.families
        for id in browsers {
            for layer in [0,1,8,20,26,100] {
                for name in [id,id+".helper",id+".helper.renderer"] {
                    let match=FullscreenVideo.candidates([.init(id:1,owner:501,layer:layer,frame:window)],
                        screens:[surface],topInsets:[38],presenting:501,matches:{_ in FullscreenVideo.player(name,registered:browsers)})
                    XCTAssertEqual(match.count,1,name)
                    guard let candidate=match.first else { continue }
                    var plan=FullscreenVideo()
                    XCTAssertEqual(plan.apply([.init(surface:candidate,report:.playing)],now:10).blocked,[0],name)
                }
            }
        }
    }
}
