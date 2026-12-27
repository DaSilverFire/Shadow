// A one-run key for the disposable update test. No Keychain access.
import Foundation
import CryptoKit

let key = Curve25519.Signing.PrivateKey()
let destination = URL(fileURLWithPath: CommandLine.arguments[1])
try key.rawRepresentation.base64EncodedData().write(to: destination, options: .withoutOverwriting)
print(key.publicKey.rawRepresentation.base64EncodedString())
