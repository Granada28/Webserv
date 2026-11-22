static const std::string cleanLocationRoot(const LocationBlock& loc, const std::string& uri) {
    std::string root = trimTrailingSlashes(loc.root);
    std::string rel_path;

    // Strip the location prefix from the request URI (alias behavior)
    if (uri.rfind(loc.path, 0) == 0) {
        rel_path = uri.substr(loc.path.length());
    } else {
        rel_path = uri;
    }

    // Ensure leading slash if relative path is not empty
    if (!rel_path.empty() && rel_path[0] != '/') {
        rel_path = "/" + rel_path;
    }

    return root + rel_path;
}

// ════════════════════════════════════════════════════════════════════════
// Resolves the full disk path of the requested resource
// ════════════════════════════════════════════════════════════════════════
bool Client::get_target_path(const LocationBlock* loc)
{
    const std::string& uri = parser.request.path;

    if (loc && !loc->root.empty()) {
        _targetPath = cleanLocationRoot(*loc, uri);
    }
    else if (_serverBlock && !_serverBlock->root.empty()) {
        _targetPath = trimTrailingSlashes(_serverBlock->root) + uri;
    }
    else {
        _statusCode = 500;
        std::cout << "[ERROR] Error get_target_path: No root given for server nor location block" << std::endl;
        return false;
    }

    std::cout << "[DEBUG] Resolved target path: " << _targetPath << std::endl;
    return true;
}