import Foundation
import ShadowCore

// A saved voice belongs to a movement family. The ferret and the skunk
// share a cue number but must never share a voice recording.
enum PetSoundID {
    static func voice(_ family: PetSpecies, _ cue: Int32) -> String {
        "voice.\(family.rawValue).\(cue)"
    }
    static func effect(_ effect: PetEffect) -> String { "effect.\(effect.rawValue)" }
}

struct SoundChoice: Identifiable {
    let id: String
    let title: String
    let group: String
    let symbol: String
    let cue: Int32?
    let effect: PetEffect?

    static func choices(for species: PetSpecies) -> [Self] {
        let pair: [(SCVoiceCue, String)]
        switch species {
        case .cat: pair = [(SCVoiceMeow, "Meow"), (SCVoicePurr, "Purr")]
        case .dog: pair = [(SCVoiceBark, "Bark"), (SCVoicePant, "Pant")]
        case .fox: pair = [(SCVoiceYip, "Yip"), (SCVoiceChuckle, "Chuckle")]
        case .rabbit: pair = [(SCVoiceSniff, "Nose sniff"), (SCVoiceThump, "Thump")]
        case .redPanda: pair = [(SCVoiceTwitter, "Twitter"), (SCVoiceTrill, "Trill")]
        case .raccoon: pair = [(SCVoiceChitter, "Chitter"), (SCVoicePatter, "Patter")]
        case .otter: pair = [(SCVoiceWhistle, "Whistle"), (SCVoicePeep, "Peep")]
        case .ferret: pair = [(SCVoiceDook, "Dook"), (SCVoiceRustle, "Rustle")]
        case .squirrel: pair = [(SCVoiceChitter, "Chitter"), (SCVoiceTwitter, "Twitter")]
        case .skunk: pair = [(SCVoiceSniff, "Nose sniff"), (SCVoiceRustle, "Rustle")]
        case .hamster: pair = [(SCVoiceTwitter, "Twitter"), (SCVoicePeep, "Peep")]
        case .guineaPig: pair = [(SCVoiceWhistle, "Whistle"), (SCVoiceTrill, "Trill")]
        case .wolf: pair = [(SCVoiceHowl, "Howl"), (SCVoiceHuff, "Huff")]
        case .bear: pair = [(SCVoiceGrunt, "Grunt"), (SCVoiceHum, "Hum")]
        }
        var choices = pair.map { raw, label -> Self in
            let cue = Int32(raw.rawValue)
            return Self(id: PetSoundID.voice(species, cue), title: label,
                        group: species.rawValue.capitalized + " voice", symbol: "waveform",
                        cue: cue, effect: nil)
        }
        func section(_ group: String, _ icon: String, _ entries: [(PetEffect, String)]) {
            for (effect, title) in entries {
                choices.append(Self(id: PetSoundID.effect(effect), title: title, group: group,
                                    symbol: icon, cue: nil, effect: effect))
            }
        }
        section("Movement", "pawprint.fill", [
            (.paw,"Paw tap"), (.paws,"Both paws"), (.roll,"Roll"), (.spin,"Spin"), (.land,"Landing"),
            (.leap,"Jump"), (.stretch,"Stretch"), (.sniff,"Sniffing"), (.rustle,"Soft rustle")])
        section("Reactions", "sparkles", [
            (.boop,"Boop"), (.clap,"Clap"), (.pop,"Balloon pop"), (.nibble,"Nibble"), (.crunch,"Crunch"),
            (.question,"Curiosity"), (.yipUp,"Rising yip"), (.yipDown,"Falling yip"), (.twinkle,"Twinkle")])
        section("Toys & play", "tennisball.fill", [
            (.squeak,"Squeaky toy"), (.clink,"Clink"), (.bubble,"Bubble"), (.buzz,"Buzz"), (.tin,"Tin rattle"),
            (.leaves,"Leaves"), (.snow,"Snow"), (.shutter,"Shutter"), (.flip,"Flip"), (.dough,"Kneading")])
        section("Game cues", "gamecontroller.fill", [
            (.lowPing,"Low ping"), (.highPing,"High ping"), (.chime,"Chime"),
            (.drumL,"Left drum"), (.drumR,"Right drum"), (.flam,"Double drum"),
            (.tonic,"First note"), (.third,"Third note"), (.fifth,"Fifth note"), (.sixth,"Sixth note"), (.chord,"Chord")])
        return choices
    }
}
