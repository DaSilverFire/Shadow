import CryptoKit
import Darwin
import Foundation

/// Only the matching, already running copy can receive a visibility command.
/// The client must run before AppKit creates its application or delegate.
@MainActor
final class PetMacro {
    private var receiver: MacroReceiver?
    private var generation = 0

    /// nil continues ordinary startup. Exit 0 means the running app applied
    /// the request, 64 is usage, 69 unavailable/refused, 75 no confirmation.
    static func sendIfRequested(_ args: [String]) -> Int32? {
        guard args.contains(where: { PetCommand($0) != nil }) else { return nil }
        guard args.count == 1, let command = PetCommand(args[0]) else { return 64 }
        guard let endpoint = MacroEndpoint() else { return 69 }
        return endpoint.send(command)
    }

    init() {}

    func start(apply: @escaping (Bool?) -> Bool) {
        guard receiver == nil, let endpoint = MacroEndpoint() else { return }
        let ticket = generation
        receiver = MacroReceiver(endpoint) { [weak self] command in
            guard let self, self.generation == ticket else { return false }
            switch command {
            case .hide: return apply(false)
            case .show: return apply(true)
            case .toggle: return apply(nil)
            }
        }
    }

    func stop() {
        generation &+= 1
        receiver = nil
    }
}

private enum PetCommand: UInt8 {
    case hide = 1, show, toggle
    init?(_ argument: String) {
        switch argument {
        case "--hide-pet": self = .hide
        case "--show-pet": self = .show
        case "--toggle-pet": self = .toggle
        default: return nil
        }
    }
}

/// Unix-domain sockets carry no network traffic. The private directory
/// identifies the installation. Both ends independently authenticate the
/// kernel's peer audit token before transmitting or applying a command.
private struct MacroEndpoint {
    let directory: String
    let executable: String
    var path: String { directory + "/cmd" }

    private static func decode(_ value: [CChar]) -> String? {
        value.withUnsafeBytes { String(bytes: $0.prefix { $0 != 0 }, encoding: .utf8) }
    }

    init?() {
        var temp = [CChar](repeating: 0, count: Int(MAXPATHLEN))
        var exe = [CChar](repeating: 0, count: 4 * Int(MAXPATHLEN))
        let capacity = temp.count
        let n = confstr(_CS_DARWIN_USER_TEMP_DIR, &temp, capacity)
        guard n > 0, n <= capacity, getuid() == geteuid(),
              proc_pidpath(getpid(), &exe, UInt32(4 * MAXPATHLEN)) > 0,
              let base = Self.decode(temp),
              let file = Self.decode(exe) else { return nil }
        var info = stat()
        guard lstat(file, &info) == 0, (info.st_mode & S_IFMT) == S_IFREG else { return nil }
        let bundle = Bundle.main.bundleIdentifier ?? ""
        let name = "\(getuid()):\(bundle):\(file):\(info.st_dev):\(info.st_ino)"
        let key = SHA256.hash(data: Data(name.utf8)).prefix(12).map { String(format: "%02x", $0) }.joined()
        directory = base + "shadow-" + key
        executable = file
        guard path.utf8.count < MemoryLayout.size(ofValue: sockaddr_un().sun_path) else { return nil }
    }

    var privateFolder: Bool {
        var info = stat()
        return lstat(directory, &info) == 0 && (info.st_mode & S_IFMT) == S_IFDIR
            && info.st_uid == geteuid() && (info.st_mode & 0o077) == 0
    }

    private func isPeer(_ fd: Int32) -> Bool {
        var user = uid_t(), group = gid_t(), token = audit_token_t()
        var size = socklen_t(MemoryLayout.size(ofValue: token))
        guard getpeereid(fd, &user, &group) == 0, user == geteuid(),
              getsockopt(fd, SOL_LOCAL, LOCAL_PEERTOKEN, &token, &size) == 0,
              size == MemoryLayout.size(ofValue: token) else { return false }
        var exe = [CChar](repeating: 0, count: 4 * Int(MAXPATHLEN))
        return proc_pidpath_audittoken(&token, &exe, UInt32(4 * MAXPATHLEN)) > 0
            && Self.decode(exe) == executable
    }

    private func openSocket() -> Int32? {
        let fd = socket(AF_LOCAL, SOCK_STREAM, 0)
        guard fd >= 0 else { return nil }
        var one: Int32 = 1
        guard fcntl(fd, F_SETFD, FD_CLOEXEC) == 0, fcntl(fd, F_SETFL, O_NONBLOCK) == 0,
              setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, socklen_t(MemoryLayout.size(ofValue: one))) == 0 else {
            close(fd)
            return nil
        }
        return fd
    }

    private func address(_ fd: Int32, _ use: (Int32, UnsafePointer<sockaddr>, socklen_t) -> Int32) -> Bool {
        var addr = sockaddr_un()
        addr.sun_family = sa_family_t(AF_LOCAL)
        let size = MemoryLayout.size(ofValue: addr)
        addr.sun_len = UInt8(size)
        withUnsafeMutableBytes(of: &addr.sun_path) { bytes in
            path.utf8CString.withUnsafeBytes { bytes.copyBytes(from: $0) }
        }
        return withUnsafePointer(to: &addr) {
            $0.withMemoryRebound(to: sockaddr.self, capacity: 1) {
                use(fd, $0, socklen_t(size)) == 0
            }
        }
    }

    func listenSocket() -> Int32? {
        var info = stat()
        if lstat(path, &info) == 0 {
            guard (info.st_mode & S_IFMT) == S_IFSOCK, info.st_uid == geteuid(), unlink(path) == 0 else { return nil }
        } else if errno != ENOENT { return nil }
        guard let fd = openSocket() else { return nil }
        guard address(fd, Darwin.bind), listen(fd, 8) == 0 else {
            close(fd)
            return nil
        }
        return fd
    }

    private func read(_ fd: Int32, timeout: Int32) -> UInt8? {
        var event = pollfd(fd: fd, events: Int16(POLLIN), revents: 0)
        var bytes: (UInt8, UInt8) = (0, 0)
        guard poll(&event, 1, timeout) == 1, recv(fd, &bytes, 2, 0) == 1 else { return nil }
        return bytes.0
    }

    func send(_ command: PetCommand) -> Int32 {
        guard privateFolder, let fd = openSocket() else { return 69 }
        defer { close(fd) }
        guard address(fd, Darwin.connect), isPeer(fd) else { return 69 }
        var request = command.rawValue
        // A lost acknowledgement is ambiguous. Never replay a toggle.
        guard Darwin.send(fd, &request, 1, 0) == 1, let ack = read(fd, timeout: 1800) else { return 75 }
        return ack == 1 ? 0 : 69
    }

    func receive(_ fd: Int32, apply: @escaping @MainActor (PetCommand) -> Bool) {
        let peer = accept(fd, nil, nil)
        guard peer >= 0 else { return }
        defer { close(peer) }
        var one: Int32 = 1
        guard fcntl(peer, F_SETFD, FD_CLOEXEC) == 0,
              setsockopt(peer, SOL_SOCKET, SO_NOSIGPIPE, &one, socklen_t(MemoryLayout.size(ofValue: one))) == 0,
              let byte = read(peer, timeout: 160), let command = PetCommand(rawValue: byte), isPeer(peer) else { return }
        let deadline = DispatchTime.now() + .milliseconds(1400)
        let handled = DispatchQueue.main.sync {
            DispatchTime.now() < deadline && apply(command)
        }
        var ack: UInt8 = handled ? 1 : 0
        _ = Darwin.send(peer, &ack, 1, 0)
    }
}

/// Own the directory lock as well as the listener. A second app cannot
/// steal a live endpoint. A later start can clean up after an unclean exit.
private final class MacroReceiver {
    private let endpoint: MacroEndpoint
    private let lock: Int32
    private let source: DispatchSourceRead

    init?(_ endpoint: MacroEndpoint, apply: @escaping @MainActor (PetCommand) -> Bool) {
        guard (mkdir(endpoint.directory, 0o700) == 0 || errno == EEXIST), endpoint.privateFolder else { return nil }
        let lock = open(endpoint.directory, O_RDONLY | O_DIRECTORY | O_EXLOCK | O_NONBLOCK | O_CLOEXEC | O_NOFOLLOW)
        guard lock >= 0 else { return nil }
        guard let fd = endpoint.listenSocket() else {
            close(lock)
            return nil
        }
        self.endpoint = endpoint
        self.lock = lock
        let queue = DispatchQueue(label: "Shadow.pet-visibility", qos: .userInitiated)
        source = DispatchSource.makeReadSource(fileDescriptor: fd, queue: queue)
        source.setEventHandler { endpoint.receive(fd, apply: apply) }
        source.setCancelHandler { close(fd) }
        source.resume()
    }

    deinit {
        source.cancel()
        unlink(endpoint.path)
        rmdir(endpoint.directory)
        close(lock)
    }
}
