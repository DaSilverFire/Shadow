import Foundation

/// One user-initiated range request, capped before any data is accepted.
/// A server ignoring Range must never turn a 3 MB choice into a 260 MB
/// background download. GitHub's redirect carries the range to the CDN.
final class PetTransfer: NSObject, URLSessionDataDelegate, @unchecked Sendable {
    private let start, count, total: Int
    private let report: @Sendable (Double) -> Void
    private let guardLock = NSLock()
    private var requestTask: URLSessionDataTask?
    private var cancelled = false
    // Apart from cancellation and initial setup, the session's serial
    // delegate queue owns these three values.
    private var bytes = Data()
    private var last = 0
    private var ready: CheckedContinuation<Data, Error>?
    private var failure: Error?
    init(start: Int, count: Int, total: Int, report: @escaping @Sendable (Double) -> Void) {
        self.start = start
        self.count = count
        self.total = total
        self.report = report
    }
    var range: String { "bytes=\(start)-\(start+count-1)" }
    private func allowed(_ url: URL?) -> Bool {
        guard let url, url.scheme == "https", let host = url.host?.lowercased(), url.user == nil,
            url.password == nil, url.port == nil || url.port == 443
        else { return false }
        return [
            "github.com", "release-assets.githubusercontent.com", "objects.githubusercontent.com",
            "github-releases.githubusercontent.com",
        ].contains(host)
    }
    private func prepare(_ url: URL) -> URLRequest {
        var request = URLRequest(url: url, cachePolicy: .reloadIgnoringLocalCacheData, timeoutInterval: 30)
        request.setValue(range, forHTTPHeaderField: "Range")
        request.setValue("identity", forHTTPHeaderField: "Accept-Encoding")
        request.setValue("application/octet-stream", forHTTPHeaderField: "Accept")
        return request
    }

    func read(_ url: URL) async throws -> Data {
        guard allowed(url), start >= 0, (1...32 * 1024 * 1024).contains(count), total >= count,
            start <= total - count
        else { throw SupplyError.index }
        let config = URLSessionConfiguration.ephemeral
        config.urlCache = nil
        config.httpCookieStorage = nil
        config.httpShouldSetCookies = false
        config.urlCredentialStorage = nil
        config.timeoutIntervalForResource = 128
        let session = URLSession(configuration: config, delegate: self, delegateQueue: nil)
        defer { session.finishTasksAndInvalidate() }
        return try await withTaskCancellationHandler {
            try await withCheckedThrowingContinuation { callback in
                guardLock.lock()
                guard requestTask == nil, !cancelled else {
                    guardLock.unlock()
                    callback.resume(throwing: CancellationError())
                    return
                }
                ready = callback
                let task = session.dataTask(with: prepare(url))
                requestTask = task
                guardLock.unlock()
                task.resume()
            }
        } onCancel: {
            self.stop()
        }
    }
    private func stop() {
        guardLock.lock()
        cancelled = true
        let task = requestTask
        guardLock.unlock()
        task?.cancel()
    }
    func urlSession(
        _ session: URLSession, task: URLSessionTask,
        willPerformHTTPRedirection response: HTTPURLResponse,
        newRequest request: URLRequest, completionHandler: @escaping (URLRequest?) -> Void
    ) {
        guard let url = request.url, allowed(url) else {
            failure = SupplyError.offline
            completionHandler(nil)
            return
        }
        completionHandler(prepare(url))
    }
    func accepts(_ response: URLResponse) -> Bool {
        guard let http = response as? HTTPURLResponse, allowed(http.url), http.statusCode == 206,
            http.expectedContentLength == count || http.expectedContentLength == -1,
            http.value(forHTTPHeaderField: "Content-Range") == "bytes \(start)-\(start+count-1)/\(total)"
        else { return false }
        return true
    }
    func urlSession(
        _ session: URLSession, dataTask: URLSessionDataTask, didReceive response: URLResponse,
        completionHandler: @escaping (URLSession.ResponseDisposition) -> Void
    ) {
        guard accepts(response) else {
            failure = SupplyError.offline
            completionHandler(.cancel)
            return
        }
        bytes.reserveCapacity(count)
        completionHandler(.allow)
    }
    func urlSession(_ session: URLSession, dataTask: URLSessionDataTask, didReceive chunk: Data) {
        guard chunk.count <= count - bytes.count else {
            failure = SupplyError.damaged
            dataTask.cancel()
            return
        }
        bytes.append(chunk)
        if bytes.count - last >= max(count / 40, 4096) || bytes.count == count {
            last = bytes.count
            report(Double(last) / Double(count))
        }
    }
    func urlSession(_ session: URLSession, task: URLSessionTask, didCompleteWithError error: Error?) {
        guard let callback = ready else { return }
        ready = nil
        if let error = failure ?? error {
            callback.resume(throwing: error)
        } else if bytes.count != count {
            callback.resume(throwing: SupplyError.damaged)
        } else {
            callback.resume(returning: bytes)
        }
    }
}

extension PetSupply {
    func fetch(_ item: Entry, local: URL?, progress: @escaping @Sendable (Double) -> Void) async throws {
        guard let catalog, let start = item.offset, entries.contains(item), !item.included
        else { throw SupplyError.index }
        try Task.checkCancellation()
        let data: Data
        if let source = localPack(local) {
            data = try extract(item, from: source)
        } else {
            let request = PetTransfer(
                start: start, count: item.length, total: catalog.size, report: progress)
            do { data = try await request.read(catalog.url) } catch let error as SupplyError {
                throw error
            } catch {
                try Task.checkCancellation()
                throw SupplyError.offline
            }
        }
        try Task.checkCancellation()
        try install(data, as: item)
    }
}
