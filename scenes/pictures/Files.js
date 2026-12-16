.pragma library

function files(raw) {
    try {
        const parsed = JSON.parse(raw)
        return parsed && typeof parsed === "object" && !Array.isArray(parsed) ? parsed : {}
    } catch (_) {
        return {}
    }
}

function local(path) {
    if (typeof path !== "string") return ""
    if (path.startsWith("/")) return "file://" + path.split("/").map(encodeURIComponent).join("/")
    return path.startsWith("file:///") ? path : ""
}
