import AppKit

/// What VoiceOver would find: every element with its role, name and value.
func ask(_ e: NSObject, _ what: String) -> Any? { e.responds(to: Selector((what))) ? e.perform(Selector((what)))?.takeUnretainedValue() : nil }
/// A method that answers yes or no.
func yes(_ e: NSObject, _ what: String) -> Bool {
    let sel = Selector((what))
    guard e.responds(to: sel), let m = class_getMethodImplementation(type(of: e), sel) else { return false }
    typealias F = @convention(c) (NSObject, Selector) -> Bool
    return unsafeBitCast(m, to: F.self)(e, sel)
}
func children(_ e: NSObject) -> [NSObject] { (ask(e, "accessibilityChildren") as? [Any] ?? []).compactMap { $0 as? NSObject } }
func dump(_ e: NSObject, _ depth: Int = 0, _ out: inout [String]) {
    guard depth < 40 else { return }
    let role = ask(e, "accessibilityRole") as? String ?? "?", label = ask(e, "accessibilityLabel") as? String ?? "", title = ask(e, "accessibilityTitle") as? String ?? ""
    let value = ask(e, "accessibilityValue").map { "\($0)" } ?? "", help = ask(e, "accessibilityHelp") as? String ?? ""
    let chosen = yes(e, "isAccessibilitySelected"), words = ask(e, "accessibilityValueDescription") as? String ?? "", off = e.responds(to: Selector(("isAccessibilityEnabled"))) && !yes(e, "isAccessibilityEnabled")
    out.append(String(repeating: "  ", count: depth) + role.replacingOccurrences(of: "AX", with: "") + " '" + label + "'" + (title.isEmpty || title == label ? "" : " title '\(title)'") + (value.isEmpty ? "" : " = \(value)") + (words.isEmpty ? "" : " \"\(words)\"") + (off ? " (off)" : "") + (chosen ? " (chosen)" : "") + (help.isEmpty ? "" : "  [\(help.prefix(40))]"))
    for c in children(e) { dump(c, depth + 1, &out) }
}
func find(_ label: String, in e: NSObject, _ depth: Int = 0) -> NSObject? {
    guard depth < 40 else { return nil }
    if (ask(e, "accessibilityLabel") as? String) == label || (ask(e, "accessibilityTitle") as? String) == label { return e }
    for c in children(e) { if let f = find(label, in: c, depth + 1) { return f } }
    return nil
}
