# Builds the Windows app with MinGW-w64, on a Mac, Linux or Windows. script/windows.sh calls this.
#   make -C Windows OUT=/somewhere            Shadow.exe
#   make -C Windows OUT=/somewhere tools      and what tests it
#   Keep the optional .shadowpack next to the test programs, outside the portable folder.
CC = x86_64-w64-mingw32-gcc
CXX = x86_64-w64-mingw32-g++
RC = x86_64-w64-mingw32-windres
PYTHON ?= python3
OUT ?= ../.build/windows
PETS ?= ../Assets/Cats
# Keep the two 0.7.0 packs distinct. Preview includes the three new pets.
# Use PLAYROOM=1 when building its matching isolated test clients.
PLAYROOM ?= $(if $(filter preview $(OUT)/RoomPreview.exe,$(MAKECMDGOALS)),1,0)
petMode = $(if $(filter 1,$(PLAYROOM)),playroom,desktop)
FLAGS = -std=c++20 -O2 -Wall -Wextra -Wno-unknown-pragmas -Wno-missing-field-initializers -Wno-cast-function-type \
	-I ../Sources/ShadowCore/include -I ../Sources/ShadowCore -I App -MMD -MP
LIBS = -ld3d11 -ldxgi -ld2d1 -ldwrite -lole32 -loleaut32 -luuid -lwindowscodecs -lgdi32 -luser32 -lshell32 -lshlwapi \
	-ladvapi32 -lwinmm -ldwmapi -lwtsapi32 -lshcore -lhid -lksuser -lversion -limm32 -lcrypt32 -lcomdlg32 -lbcrypt -lwinhttp -lruntimeobject -loleacc -lmmdevapi -lmfuuid

core = $(patsubst ../Sources/ShadowCore/%.cpp,$(OUT)/o/core-%.o,$(wildcard ../Sources/ShadowCore/*.cpp))
verify = $(OUT)/o/monocypher.o $(OUT)/o/monocypher-ed25519.o
parts = $(verify) $(patsubst App/%.cpp,$(OUT)/o/%.o,$(filter-out App/Main.cpp,$(wildcard App/*.cpp)))

testParts = $(filter-out $(OUT)/o/PetHome.o,$(parts)) $(OUT)/o/test-TestLibrary.o

app: $(OUT)/Shadow.exe
tools: $(OUT)/Daily.exe $(OUT)/Grove.exe $(OUT)/Transfers.exe $(OUT)/Media.exe $(OUT)/Arrows.exe $(OUT)/Wander.exe $(OUT)/Updates.exe $(OUT)/Future.exe $(OUT)/PetFiles.exe $(OUT)/Reactions.exe $(OUT)/Mouths.exe $(OUT)/Creator.exe $(OUT)/Features.exe $(OUT)/Draw.exe $(OUT)/Pages.exe $(OUT)/Rehearse.exe $(OUT)/Drive.exe $(OUT)/Trial.exe $(OUT)/Hum.exe $(OUT)/Closes.exe $(OUT)/Package.exe $(OUT)/Behavior.exe $(OUT)/remote/LibraryQueue.exe

$(OUT)/Shadow.exe: $(core) $(parts) $(OUT)/o/Main.o $(OUT)/o/Shadow.res
	$(CXX) -mwindows -municode -static -s -o $@ $^ $(LIBS)
$(OUT)/Draw.exe: $(core) $(testParts) $(OUT)/o/test-Draw.o $(OUT)/o/Signs.res
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
# The creator test observes gesture diagnostics in memory and needs no file logger.
$(OUT)/Creator.exe: $(core) $(filter-out $(OUT)/o/Base.o,$(testParts)) $(OUT)/o/test-Creator.o $(OUT)/o/Shadow.res
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
# Offscreen update rehearsals use a small instrumented copy at each version.
updater = $(verify) $(OUT)/o/Base.o $(OUT)/o/UpdateCatalog.o $(OUT)/o/UpdatePackage.o $(OUT)/o/UpdateInstall.o $(OUT)/o/UpdateTransport.o
$(OUT)/Updates.exe: $(updater) $(OUT)/o/test-Updates.o $(OUT)/o/Fixture.res
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
$(OUT)/Transfers.exe: $(filter-out $(OUT)/o/UpdateTransport.o,$(updater)) $(OUT)/o/test-Transfers.o
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
# A private transport in place of WinHTTP. The only pack is one level up.
$(OUT)/remote/LibraryQueue.exe: $(core) $(filter-out $(OUT)/o/UpdateTransport.o,$(testParts)) $(OUT)/o/test-LibraryQueue.o $(OUT)/o/Shadow.res
	mkdir -p $(OUT)/remote
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
$(OUT)/Future.exe: $(updater) $(OUT)/o/test-Updates.o $(OUT)/o/Next.res
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
$(OUT)/o/Fixture.res: ../Tests/Windows/UpdateFixture.rc Version.h | $(OUT)/o
	$(RC) -O coff $< -o $@
$(OUT)/o/Next.res: ../Tests/Windows/UpdateFixture.rc Version.h | $(OUT)/o
	$(RC) -DNEW_FIXTURE -O coff $< -o $@
# Compile the actual media reader with a private in-memory WinRT producer.
$(OUT)/Media.exe: $(core) $(filter-out $(OUT)/o/NowPlaying.o,$(testParts)) $(OUT)/o/test-Media.o
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
$(OUT)/Arrows.exe: $(OUT)/o/Base.o $(OUT)/o/CursorArrows.o $(OUT)/o/CursorInk.o $(OUT)/o/ArrowSensor.o $(OUT)/o/TipShapes.o $(OUT)/o/Pointer.o $(OUT)/o/test-Arrows.o
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
tools: $(OUT)/Taskbar.exe
$(OUT)/Taskbar.exe: $(core) $(addprefix $(OUT)/o/,Base.o Drawing.o EdgePlay.o World.o Taskbar.o ScreenSurvey.o NowPlaying.o ArrowSensor.o CursorInk.o CursorArrows.o TipShapes.o Pointer.o test-Taskbar.o)
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
$(OUT)/Wander.exe: $(core) $(testParts) $(OUT)/o/test-Wander.o $(OUT)/o/Shadow.res
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
$(OUT)/PetFiles.exe: $(core) $(testParts) $(OUT)/o/test-PetFiles.o $(OUT)/o/Shadow.res
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
$(OUT)/Grove.exe: $(core) $(testParts) $(OUT)/o/test-Grove.o $(OUT)/o/Shadow.res
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
tools: $(OUT)/Sounds.exe $(OUT)/AudioDevice.exe $(OUT)/RhythmDevice.exe $(OUT)/ArtRoutes.exe $(OUT)/Drawing.exe $(OUT)/Custom.exe
# Include the production worker in a test with simulated OS interfaces.
# Deliberately omit the device library and the desktop window adapter.
$(OUT)/RhythmDevice.exe: $(core) $(OUT)/o/test-RhythmDevice.o
	$(CXX) -municode -static -s -o $@ $^ -lole32 -luuid
tools: $(OUT)/Overlay.exe
$(OUT)/Overlay.exe: $(core) $(testParts) $(OUT)/o/test-Overlay.o $(OUT)/o/Shadow.res
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
$(OUT)/Custom.exe: $(core) $(testParts) $(OUT)/o/test-Custom.o $(OUT)/o/Shadow.res
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
$(OUT)/ArtRoutes.exe: $(core) $(testParts) $(OUT)/o/test-ArtRoutes.o $(OUT)/o/Shadow.res
	$(CXX) -static -s -o $@ $^ $(LIBS)
$(OUT)/Drawing.exe: $(core) $(testParts) $(OUT)/o/test-Drawing.o $(OUT)/o/Shadow.res
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
# A simulated endpoint, linked with the same two workers, never a physical device.
$(OUT)/AudioDevice.exe: $(core) $(filter-out $(OUT)/o/Foley.o $(OUT)/o/Voice.o $(OUT)/o/SoundHome.o,$(testParts)) $(OUT)/o/test-AudioDevice.o $(OUT)/o/Shadow.res
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
$(OUT)/Sounds.exe: $(core) $(testParts) $(OUT)/o/test-Sounds.o $(OUT)/o/Shadow.res
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
$(OUT)/GroveBridge.exe: $(core) $(testParts) $(OUT)/o/test-GroveBridge.o $(OUT)/o/Shadow.res
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
$(OUT)/Features.exe: $(core) $(testParts) $(OUT)/o/test-Features.o $(OUT)/o/Shadow.res
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
# Optional compatibility test. The same driver built with 0.4.0 reads a private library.
$(OUT)/Profiles.exe: $(core) $(testParts) $(OUT)/o/test-ProfileBridge.o $(OUT)/o/Shadow.res
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
# Optional compatibility check with private 43, 52 and 54 reader binaries.
$(OUT)/OutfitBridge.exe: $(core) $(testParts) $(OUT)/o/test-OutfitBridge.o $(OUT)/o/Shadow.res
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
$(OUT)/Reactions.exe: $(core) $(testParts) $(OUT)/o/test-Reactions.o $(OUT)/o/Shadow.res
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
$(OUT)/Mouths.exe: $(core) $(testParts) $(OUT)/o/test-Mouths.o $(OUT)/o/Shadow.res
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
$(OUT)/Rehearse.exe: $(core) $(testParts) $(OUT)/o/test-Rehearse.o $(OUT)/o/Shadow.res
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
$(OUT)/Pages.exe: $(core) $(testParts) $(OUT)/o/test-Pages.o $(OUT)/o/Shadow.res
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
$(OUT)/Drive.exe: $(OUT)/o/Base.o $(OUT)/o/test-Drive.o
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
$(OUT)/Hum.exe: $(core) $(testParts) $(OUT)/o/test-Hum.o
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
$(OUT)/Closes.exe: $(OUT)/o/Base.o $(OUT)/o/test-Closes.o
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
$(OUT)/Package.exe: $(OUT)/o/Base.o $(OUT)/o/test-Package.o
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
$(OUT)/Trial.exe: $(OUT)/o/Base.o $(OUT)/o/test-Trial.o
	$(CXX) -municode -static -s -o $@ $^ $(LIBS) -lpdh
$(OUT)/Behavior.exe: $(core) $(OUT)/o/Behavior.o
	$(CXX) -static -s -o $@ $^

$(verify): $(OUT)/o/%.o: ThirdParty/Monocypher/%.c | $(OUT)/o
	$(CC) -std=c99 -O2 -ffunction-sections -fdata-sections -MMD -MP -c $< -o $@
$(OUT)/o/core-%.o: ../Sources/ShadowCore/%.cpp | $(OUT)/o
	$(CXX) $(FLAGS) -std=c++17 -c $< -o $@
$(OUT)/o/%.o: App/%.cpp | $(OUT)/o
	$(CXX) $(FLAGS) -c $< -o $@
$(OUT)/o/test-%.o: ../Tests/Windows/%.cpp | $(OUT)/o
	$(CXX) $(FLAGS) -c $< -o $@
$(OUT)/o/Behavior.o: ../Tests/Core/Behavior.cpp | $(OUT)/o
	$(CXX) $(FLAGS) -std=c++17 -c $< -o $@
roomImages = $(foreach t,day night,$(foreach s,sunroom orchard coast alpine pond,../Art/Rooms/$(s)-$(t).jpg) ../Art/Rooms/alcove-$(t).png ../Art/Rooms/accents-$(t).png)
$(OUT)/o/Shadow.res: Shadow.rc Shadow.manifest $(wildcard ../Art/Living/*.png) Version.h ../Art/Audio/Companion.sfx $(roomImages) $(OUT)/pets/Cats.rc $(OUT)/dreams/Dreams.rc $(wildcard Art/*) $(wildcard ../Assets/Sounds/*) ../Assets/Shadow.ico ../Assets/Tangerine.png | $(OUT)/o
	$(RC) -I $(OUT)/pets -I $(OUT)/dreams -O coff $< -o $@
$(OUT)/dreams/Dreams.rc: ../Sources/ShadowMac/DreamTiles.swift $(wildcard Art/Dream-*.png) ../script/windows_dreams.py | $(OUT)/o
	$(PYTHON) -B ../script/windows_dreams.py $(OUT)/dreams
# A shared catalog, every portrait, 12 or 21 complete pets and the other 12 movement rigs.
# The versioned .shadowpack goes beside the build products, never inside the app.
$(OUT)/o/collection-$(petMode): | $(OUT)/o
	rm -f $(OUT)/o/collection-desktop $(OUT)/o/collection-playroom
	touch $@
$(OUT)/pets/Cats.rc: $(wildcard $(PETS)/*) ../script/pack.py ../Art/Pipeline/Library/bundle.py Version.h PetResources.py $(OUT)/o/collection-$(petMode)
	$(PYTHON) -B PetResources.py $(PETS) $(OUT)/pets $(if $(filter 1,$(PLAYROOM)),--playroom)
$(OUT)/o/Signs.res: Signs.rc Art/Signs.png | $(OUT)/o
	$(RC) -O coff $< -o $@
$(OUT)/o:
	mkdir -p $@
.PHONY: app tools
-include $(wildcard $(OUT)/o/*.d)

# The UI preview uses the same renderer and a separate profile. Link only the
# per-window cursor. The optional Living layer uses Stage with no cursor
# replacement, input hooks, raw devices or update installer.
roomFiles = Front StudioTray UpdatePage Pointer Prefs PetStorage PetSupply CreatorStore LivingGuestStore SoundHome KeyService SignIn
desktopFiles = Desktop DesktopLiving Senses ArtWatch Updates UpdateInstall UpdateTransport
roomParts = $(filter-out $(addprefix $(OUT)/o/,$(addsuffix .o,$(roomFiles) $(desktopFiles))),$(parts)) $(addprefix $(OUT)/o/preview-,$(addsuffix .o,$(roomFiles)))
$(OUT)/o/preview-%.o: App/%.cpp App/ProfileRoot.hpp | $(OUT)/o
	$(CXX) $(FLAGS) -DSHADOW_ROOM_PREVIEW -c $< -o $@
$(OUT)/o/RoomPreview.o: Preview/RoomPreview.cpp App/ProfileRoot.hpp | $(OUT)/o
	$(CXX) $(FLAGS) -DSHADOW_ROOM_PREVIEW -c $< -o $@
$(OUT)/o/RoomPreview.res: $(OUT)/o/Shadow.res Preview/Living.manifest
	$(RC) -DSHADOW_ROOM_PREVIEW -I $(OUT)/pets -I $(OUT)/dreams -O coff Shadow.rc -o $@
$(OUT)/RoomPreview.exe: $(core) $(roomParts) $(OUT)/o/RoomPreview.o $(OUT)/o/RoomPreview.res
	$(CXX) -mwindows -municode -static -s -o $@ $^ $(LIBS)
preview: $(OUT)/RoomPreview.exe
.PHONY: preview
$(OUT)/SoundFormats.exe: $(OUT)/o/SoundFormat.o $(OUT)/o/SoundInterchange.o $(OUT)/o/test-SoundFormats.o
	$(CXX) -static -s -o $@ $^
$(OUT)/SoundLibraryTests.exe: $(core) $(roomParts) $(OUT)/o/test-SoundLibraryTests.o $(OUT)/o/RoomPreview.res
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
$(OUT)/SoundPages.exe: $(core) $(filter-out $(OUT)/o/PetHome.o,$(roomParts)) $(OUT)/o/test-TestLibrary.o $(OUT)/o/test-SoundPages.o $(OUT)/o/RoomPreview.res
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
sound-tests: $(OUT)/SoundFormats.exe $(OUT)/SoundLibraryTests.exe $(OUT)/SoundPages.exe
.PHONY: sound-tests
$(OUT)/Visibility.exe: $(OUT)/o/test-Visibility.o
	$(CXX) -static -s -o $@ $^
$(OUT)/DragRecovery.exe: $(core) $(OUT)/o/test-DragRecovery.o
	$(CXX) -static -s -o $@ $^
$(OUT)/MoveSequence.exe: $(core) $(filter-out $(OUT)/o/PetHome.o,$(roomParts)) $(OUT)/o/test-TestLibrary.o $(OUT)/o/test-MoveSequence.o $(OUT)/o/RoomPreview.res
	$(CXX) -static -s -o $@ $^ $(LIBS)
$(OUT)/MovePage.exe: $(core) $(filter-out $(OUT)/o/PetHome.o,$(roomParts)) $(OUT)/o/test-TestLibrary.o $(OUT)/o/test-MovePage.o $(OUT)/o/RoomPreview.res
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
$(OUT)/MoveSweeps.exe: $(core) $(filter-out $(OUT)/o/PetHome.o,$(roomParts)) $(OUT)/o/test-TestLibrary.o $(OUT)/o/test-MoveSweeps.o $(OUT)/o/RoomPreview.res
	$(CXX) -static -s -o $@ $^ $(LIBS)
move-tests: $(OUT)/MoveSequence.exe $(OUT)/MovePage.exe $(OUT)/MoveSweeps.exe $(OUT)/DragRecovery.exe
.PHONY: move-tests
tools: $(OUT)/Visibility.exe $(OUT)/DragRecovery.exe sound-tests
$(OUT)/Living.exe: $(core) $(filter-out $(OUT)/o/PetHome.o,$(roomParts)) $(OUT)/o/test-TestLibrary.o $(OUT)/o/test-Living.o $(OUT)/o/RoomPreview.res
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
living-tests: $(OUT)/Living.exe
# Exercise the release controller's actual shared-stage adapter with synthetic
# input. No desktop thread, cursor ownership, audio or sign-in changes.
$(OUT)/DeskGroup.exe: $(core) $(testParts) $(OUT)/o/test-DeskGroup.o $(OUT)/o/Shadow.res
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
living-tests: $(OUT)/DeskGroup.exe
.PHONY: living-tests
$(OUT)/Wallpaper.exe: $(core) $(filter-out $(OUT)/o/PetHome.o,$(roomParts)) $(OUT)/o/test-TestLibrary.o $(OUT)/o/test-Wallpaper.o $(OUT)/o/RoomPreview.res
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
wallpaper-tests: $(OUT)/Wallpaper.exe
.PHONY: wallpaper-tests
$(OUT)/Daily.exe: $(filter-out $(OUT)/o/UpdateTransport.o,$(updater)) $(OUT)/o/Updates.o $(OUT)/o/test-Daily.o
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
$(OUT)/o/preview-isolation.o: ../Tests/Windows/PreviewIsolation.cpp App/ProfileRoot.hpp | $(OUT)/o
	$(CXX) $(FLAGS) -DSHADOW_ROOM_PREVIEW -c $< -o $@
$(OUT)/PreviewIsolation.exe: $(core) $(roomParts) $(OUT)/o/preview-isolation.o $(OUT)/o/RoomPreview.res
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
# Local Creator checks only. Link the same preview objects without the
# launcher, substituting a private library populated from the pinned pack.
$(OUT)/CreatorTools.exe: $(core) $(filter-out $(OUT)/o/PetHome.o,$(roomParts)) $(OUT)/o/test-TestLibrary.o $(OUT)/o/test-CreatorTools.o $(OUT)/o/RoomPreview.res
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
tools: $(OUT)/CreatorTools.exe
# The same private offscreen harness linked to the desktop objects. Keep
# production settings redirected and use the test library in both modes.
$(OUT)/CreatorDesktop.exe: $(core) $(testParts) $(OUT)/o/test-CreatorTools.o $(OUT)/o/Shadow.res
	$(CXX) -municode -static -s -o $@ $^ $(LIBS)
tools: $(OUT)/CreatorDesktop.exe
$(OUT)/Bench.exe: $(core) $(testParts) $(OUT)/o/test-Bench.o $(OUT)/o/Shadow.res
	$(CXX) -municode -static -s -o $@ $^ $(LIBS) -lpsapi
