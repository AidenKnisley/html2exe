#include <algorithm>
#include <cerrno>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <utility>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

namespace fs = std::filesystem;

#ifndef HTML2EXE_SOURCE_DIR
#define HTML2EXE_SOURCE_DIR "."
#endif

namespace {

constexpr const char* VERSION = "0.1.0";
constexpr const char* ELECTRON_VERSION = "45.6.0";
constexpr const char* BUILDER_VERSION = "26.18.1";

struct BuildOptions {
    fs::path input;
    fs::path output;
    fs::path icon;
    std::string name;
    std::string entry;
    std::string format = "appimage";
};

void printHelp() {
    std::cout
        << "HTML2Exe " << VERSION << " - package HTML websites as Linux desktop apps\n\n"
        << "USAGE\n"
        << "  html2exe <command> [options]\n\n"
        << "COMMANDS\n"
        << "  build       Build an app from an HTML file or website folder\n"
        << "  gui         Open the optional Electron interface\n"
        << "  check       Check required build tools\n"
        << "  help        Show this help\n"
        << "  version     Show version information\n\n"
        << "BUILD OPTIONS\n"
        << "  -i, --input PATH       HTML file or folder containing index.html (required)\n"
        << "  -n, --name NAME        Name shown in the desktop app\n"
        << "  -o, --output PATH      Output directory (default: ./dist)\n"
        << "  -f, --format FORMAT    appimage, deb, or dir (default: appimage)\n"
        << "      --entry FILE       Entry HTML relative to a selected folder\n"
        << "      --icon PNG         Optional PNG application icon\n\n"
        << "EXAMPLES\n"
        << "  html2exe build -i ./my-site -n MySite -f appimage\n"
        << "  html2exe build -i ./my-site/index.html -n MySite -o ./release\n"
        << "  html2exe build -i ./my-site -n MySite --entry pages/home.html -f deb\n"
        << "  html2exe gui\n\n"
        << "The first build downloads Electron and electron-builder through npm.\n";
}

std::string trim(const std::string& value) {
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const auto last = value.find_last_not_of(" \t\r\n");
    return value.substr(first, last - first + 1);
}

std::string lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return value;
}

std::string slugify(const std::string& value) {
    std::string result;
    bool lastDash = false;
    for (unsigned char c : value) {
        if (std::isalnum(c)) {
            result.push_back(static_cast<char>(std::tolower(c)));
            lastDash = false;
        } else if (!result.empty() && !lastDash) {
            result.push_back('-');
            lastDash = true;
        }
    }
    while (!result.empty() && result.back() == '-') result.pop_back();
    if (result.empty()) result = "html-app";
    if (result.size() > 48) result.resize(48);
    return result;
}

std::string jsonEscape(const std::string& value) {
    std::ostringstream out;
    for (unsigned char c : value) {
        switch (c) {
            case '"': out << "\\\""; break;
            case '\\': out << "\\\\"; break;
            case '\b': out << "\\b"; break;
            case '\f': out << "\\f"; break;
            case '\n': out << "\\n"; break;
            case '\r': out << "\\r"; break;
            case '\t': out << "\\t"; break;
            default:
                if (c < 0x20) {
                    const char* hex = "0123456789abcdef";
                    out << "\\u00" << hex[(c >> 4) & 0x0f] << hex[c & 0x0f];
                } else {
                    out << static_cast<char>(c);
                }
        }
    }
    return out.str();
}

bool writeText(const fs::path& path, const std::string& content, std::string& error) {
    std::ofstream file(path, std::ios::binary);
    if (!file) {
        error = "Could not write " + path.string();
        return false;
    }
    file << content;
    if (!file.good()) {
        error = "Failed while writing " + path.string();
        return false;
    }
    return true;
}

bool isInside(const fs::path& root, const fs::path& candidate) {
    const fs::path relative = candidate.lexically_relative(root);
    if (relative.empty()) return candidate == root;
    auto it = relative.begin();
    return it == relative.end() || *it != "..";
}

fs::path findProjectRoot(const char* argv0) {
    std::vector<fs::path> candidates;
    std::error_code ec;
    candidates.push_back(fs::current_path(ec));

    fs::path executable = fs::absolute(argv0, ec);
    if (!ec) {
        executable = fs::weakly_canonical(executable, ec);
        if (ec) executable = fs::absolute(argv0);
        fs::path cursor = executable.parent_path();
        for (int i = 0; i < 7 && !cursor.empty(); ++i) {
            candidates.push_back(cursor);
            cursor = cursor.parent_path();
        }
    }
    candidates.emplace_back(HTML2EXE_SOURCE_DIR);

    for (const auto& candidate : candidates) {
        const fs::path root = fs::absolute(candidate, ec);
        if (!ec && fs::exists(root / "package.json") && fs::exists(root / "electron" / "main.js")) {
            return root;
        }
        ec.clear();
    }
    return {};
}

int runProcess(const std::vector<std::string>& args, const fs::path& cwd) {
    if (args.empty()) return 1;
    std::cout << "\n$";
    for (const auto& arg : args) std::cout << " " << arg;
    std::cout << "\n" << std::flush;

    const pid_t pid = fork();
    if (pid < 0) {
        std::cerr << "Could not start process: " << std::strerror(errno) << "\n";
        return 1;
    }
    if (pid == 0) {
        if (!cwd.empty() && chdir(cwd.c_str()) != 0) {
            std::cerr << "Could not change directory to " << cwd << ": " << std::strerror(errno) << "\n";
            _exit(126);
        }
        std::vector<char*> argv;
        argv.reserve(args.size() + 1);
        for (const auto& arg : args) argv.push_back(const_cast<char*>(arg.c_str()));
        argv.push_back(nullptr);
        execvp(argv[0], argv.data());
        std::cerr << "Could not execute " << args[0] << ": " << std::strerror(errno) << "\n";
        _exit(errno == ENOENT ? 127 : 126);
    }

    int status = 0;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno == EINTR) continue;
        std::cerr << "Error waiting for process: " << std::strerror(errno) << "\n";
        return 1;
    }
    if (WIFEXITED(status)) return WEXITSTATUS(status);
    if (WIFSIGNALED(status)) {
        std::cerr << "Process stopped by signal " << WTERMSIG(status) << "\n";
        return 128 + WTERMSIG(status);
    }
    return 1;
}

bool shouldSkip(const fs::path& relative) {
    static const std::vector<std::string> blocked = {
        ".git", "node_modules", ".html2exe", ".DS_Store", "Thumbs.db"
    };
    for (const auto& part : relative) {
        const std::string name = part.string();
        if (std::find(blocked.begin(), blocked.end(), name) != blocked.end()) return true;
    }
    return false;
}

bool copyWebsite(const fs::path& source, const fs::path& destination, const std::vector<fs::path>& excludedRoots, std::string& error) {
    std::error_code ec;
    fs::create_directories(destination, ec);
    if (ec) {
        error = "Could not create staging website directory: " + ec.message();
        return false;
    }

    fs::recursive_directory_iterator it(source, fs::directory_options::skip_permission_denied, ec);
    fs::recursive_directory_iterator end;
    if (ec) {
        error = "Could not read website folder: " + ec.message();
        return false;
    }

    for (; it != end; it.increment(ec)) {
        if (ec) {
            error = "Error while scanning website: " + ec.message();
            return false;
        }
        const fs::path relative = it->path().lexically_relative(source);
        const fs::path absoluteItem = fs::weakly_canonical(it->path(), ec);
        if (ec) {
            error = "Could not resolve " + it->path().string() + ": " + ec.message();
            return false;
        }
        bool excluded = false;
        for (const auto& excludedRoot : excludedRoots) {
            if (!excludedRoot.empty() && isInside(excludedRoot, absoluteItem)) {
                excluded = true;
                break;
            }
        }
        if (excluded) {
            if (it->is_directory(ec)) it.disable_recursion_pending();
            ec.clear();
            continue;
        }
        if (shouldSkip(relative)) {
            if (it->is_directory(ec)) it.disable_recursion_pending();
            ec.clear();
            continue;
        }
        const auto status = it->symlink_status(ec);
        if (ec) {
            error = "Could not inspect " + it->path().string() + ": " + ec.message();
            return false;
        }
        if (fs::is_symlink(status)) {
            if (it->is_directory(ec)) it.disable_recursion_pending();
            ec.clear();
            continue;
        }
        const fs::path target = destination / relative;
        if (fs::is_directory(status)) {
            fs::create_directories(target, ec);
        } else if (fs::is_regular_file(status)) {
            fs::create_directories(target.parent_path(), ec);
            if (!ec) fs::copy_file(it->path(), target, fs::copy_options::overwrite_existing, ec);
        } else {
            continue;
        }
        if (ec) {
            error = "Could not copy " + it->path().string() + ": " + ec.message();
            return false;
        }
    }
    return true;
}

bool parseBuildOptions(int argc, char** argv, int start, BuildOptions& options, std::string& error) {
    for (int i = start; i < argc; ++i) {
        const std::string arg = argv[i];
        auto readValue = [&](const std::string& option, std::string& target) -> bool {
            if (i + 1 >= argc) {
                error = "Missing value after " + option;
                return false;
            }
            target = argv[++i];
            return true;
        };

        std::string value;
        if (arg == "-i" || arg == "--input") {
            if (!readValue(arg, value)) return false;
            options.input = value;
        } else if (arg == "-n" || arg == "--name") {
            if (!readValue(arg, options.name)) return false;
        } else if (arg == "-o" || arg == "--output") {
            if (!readValue(arg, value)) return false;
            options.output = value;
        } else if (arg == "-f" || arg == "--format") {
            if (!readValue(arg, options.format)) return false;
            options.format = lower(options.format);
        } else if (arg == "--entry") {
            if (!readValue(arg, options.entry)) return false;
        } else if (arg == "--icon") {
            if (!readValue(arg, value)) return false;
            options.icon = value;
        } else if (arg == "-h" || arg == "--help") {
            printHelp();
            std::exit(0);
        } else {
            error = "Unknown build option: " + arg;
            return false;
        }
    }
    return true;
}

class TemporaryDirectory {
public:
    explicit TemporaryDirectory(fs::path path) : path_(std::move(path)) {}
    ~TemporaryDirectory() {
        if (!path_.empty()) {
            std::error_code ignored;
            fs::remove_all(path_, ignored);
        }
    }
    const fs::path& path() const { return path_; }
private:
    fs::path path_;
};

int buildApp(const BuildOptions& options, const fs::path& projectRoot) {
    if (options.input.empty()) {
        std::cerr << "Error: --input is required.\n\n";
        printHelp();
        return 2;
    }
    if (options.format != "appimage" && options.format != "deb" && options.format != "dir") {
        std::cerr << "Error: format must be appimage, deb, or dir.\n";
        return 2;
    }

    std::error_code ec;
    const fs::path input = fs::weakly_canonical(options.input, ec);
    if (ec || !fs::exists(input)) {
        std::cerr << "Error: input path does not exist: " << options.input << "\n";
        return 2;
    }

    fs::path websiteRoot;
    fs::path entryFile;
    if (fs::is_regular_file(input)) {
        const std::string extension = lower(input.extension().string());
        if (extension != ".html" && extension != ".htm") {
            std::cerr << "Error: input file must end in .html or .htm.\n";
            return 2;
        }
        websiteRoot = input.parent_path();
        entryFile = input.filename();
        if (!options.entry.empty()) {
            std::cerr << "Note: --entry is ignored when --input is an HTML file.\n";
        }
    } else if (fs::is_directory(input)) {
        websiteRoot = input;
        if (!options.entry.empty()) {
            entryFile = options.entry;
        } else if (fs::exists(websiteRoot / "index.html")) {
            entryFile = "index.html";
        } else if (fs::exists(websiteRoot / "index.htm")) {
            entryFile = "index.htm";
        } else {
            std::cerr << "Error: no index.html found. Add --entry relative/path.html.\n";
            return 2;
        }
        const fs::path canonicalEntry = fs::weakly_canonical(websiteRoot / entryFile, ec);
        if (ec || !fs::is_regular_file(canonicalEntry) || !isInside(websiteRoot, canonicalEntry)) {
            std::cerr << "Error: entry HTML file is missing or outside the website folder.\n";
            return 2;
        }
        if (lower(canonicalEntry.extension().string()) != ".html" && lower(canonicalEntry.extension().string()) != ".htm") {
            std::cerr << "Error: --entry must point to an .html or .htm file.\n";
            return 2;
        }
        entryFile = canonicalEntry.lexically_relative(websiteRoot);
    } else {
        std::cerr << "Error: input must be an HTML file or a folder.\n";
        return 2;
    }

    std::string productName = options.name.empty() ? websiteRoot.filename().string() : trim(options.name);
    if (productName.empty()) productName = "HTML App";
    const std::string slug = slugify(productName);
    const std::string appId = "com.html2exe." + slug;
    const fs::path outputCandidate = options.output.empty()
        ? fs::absolute(fs::current_path() / "dist")
        : fs::absolute(options.output);
    const fs::path output = fs::weakly_canonical(outputCandidate, ec);
    if (ec) {
        std::cerr << "Error: cannot resolve output path: " << ec.message() << "\n";
        return 1;
    }
    if (output == websiteRoot) {
        std::cerr << "Error: choose an output folder outside the website source folder.\n";
        return 2;
    }

    if (!options.icon.empty()) {
        const fs::path iconPath = fs::weakly_canonical(options.icon, ec);
        if (ec || !fs::is_regular_file(iconPath) || lower(iconPath.extension().string()) != ".png") {
            std::cerr << "Error: --icon must point to an existing PNG file.\n";
            return 2;
        }
    }

    fs::create_directories(output, ec);
    if (ec) {
        std::cerr << "Error: cannot create output directory: " << ec.message() << "\n";
        return 1;
    }

    const fs::path tempRoot = fs::temp_directory_path(ec);
    if (ec) {
        std::cerr << "Error: cannot locate temporary directory: " << ec.message() << "\n";
        return 1;
    }
    const fs::path stage = tempRoot / ("html2exe-" + slug + "-" + std::to_string(getpid()));
    fs::remove_all(stage, ec);
    ec.clear();
    fs::create_directories(stage, ec);
    if (ec) {
        std::cerr << "Error: cannot create staging directory: " << ec.message() << "\n";
        return 1;
    }
    TemporaryDirectory cleanup(stage);

    std::cout << "HTML2Exe " << VERSION << "\n"
              << "Website: " << websiteRoot << "\n"
              << "Entry:   " << entryFile.generic_string() << "\n"
              << "Name:    " << productName << "\n"
              << "Format:  " << options.format << "\n"
              << "Output:  " << output << "\n\n";

    std::string error;
    std::vector<fs::path> excludedRoots;
    if (isInside(websiteRoot, output)) excludedRoots.push_back(output);
    if (isInside(websiteRoot, stage)) excludedRoots.push_back(stage);
    if (!copyWebsite(websiteRoot, stage / "site", excludedRoots, error)) {
        std::cerr << "Error: " << error << "\n";
        return 1;
    }

    std::string config = "{\n  \"entry\": \"" + jsonEscape(entryFile.generic_string()) + "\",\n"
                         "  \"productName\": \"" + jsonEscape(productName) + "\"\n}\n";
    if (!writeText(stage / "app-config.json", config, error)) {
        std::cerr << "Error: " << error << "\n";
        return 1;
    }

    if (!options.icon.empty()) {
        const fs::path iconPath = fs::weakly_canonical(options.icon);
        fs::copy_file(iconPath, stage / "icon.png", fs::copy_options::overwrite_existing, ec);
        if (ec) {
            std::cerr << "Error: could not copy icon: " << ec.message() << "\n";
            return 1;
        }
    }

    const std::string electronMain = R"JS('use strict';

const { app, BrowserWindow, shell } = require('electron');
const path = require('node:path');
const config = require('./app-config.json');

let mainWindow;

function createWindow() {
  mainWindow = new BrowserWindow({
    width: 1100,
    height: 760,
    minWidth: 640,
    minHeight: 480,
    show: false,
    title: config.productName,
    backgroundColor: '#111318',
    webPreferences: {
      contextIsolation: true,
      nodeIntegration: false,
      sandbox: true
    }
  });

  mainWindow.once('ready-to-show', () => mainWindow.show());
  mainWindow.webContents.setWindowOpenHandler(({ url }) => {
    if (url.startsWith('https://') || url.startsWith('http://')) {
      shell.openExternal(url);
    }
    return { action: 'deny' };
  });
  mainWindow.webContents.on('will-navigate', (event, url) => {
    if (url.startsWith('https://') || url.startsWith('http://')) {
      event.preventDefault();
      shell.openExternal(url);
    }
  });

  mainWindow.loadFile(path.join(__dirname, 'site', config.entry));
  mainWindow.on('closed', () => { mainWindow = null; });
}

app.whenReady().then(() => {
  app.setName(config.productName);
  createWindow();
  app.on('activate', () => {
    if (BrowserWindow.getAllWindows().length === 0) createWindow();
  });
});

app.on('window-all-closed', () => {
  if (process.platform !== 'darwin') app.quit();
});
)JS";
    if (!writeText(stage / "main.js", electronMain, error)) {
        std::cerr << "Error: " << error << "\n";
        return 1;
    }

    const std::string target = options.format == "appimage" ? "AppImage" : options.format;
    std::ostringstream package;
    package << "{\n"
            << "  \"name\": \"" << slug << "\",\n"
            << "  \"version\": \"1.0.0\",\n"
            << "  \"description\": \"Desktop application packaged from an HTML website\",\n"
            << "  \"main\": \"main.js\",\n"
            << "  \"private\": true,\n"
            << "  \"author\": \"HTML2Exe\",\n"
            << "  \"license\": \"UNLICENSED\",\n"
            << "  \"devDependencies\": {\n"
            << "    \"electron\": \"" << ELECTRON_VERSION << "\",\n"
            << "    \"electron-builder\": \"" << BUILDER_VERSION << "\"\n"
            << "  },\n"
            << "  \"build\": {\n"
            << "    \"appId\": \"" << appId << "\",\n"
            << "    \"productName\": \"" << jsonEscape(productName) << "\",\n"
            << "    \"directories\": { \"output\": \"" << jsonEscape(output.string()) << "\" },\n"
            << "    \"files\": [\"main.js\", \"app-config.json\", \"site/**/*" << "\"";
    if (!options.icon.empty()) package << ", \"icon.png\"";
    package << "],\n"
            << "    \"linux\": {\n"
            << "      \"target\": [\"" << target << "\"],\n"
            << "      \"category\": \"Utility\"";
    if (!options.icon.empty()) package << ",\n      \"icon\": \"icon.png\"";
    package << "\n    }\n"
            << "  }\n"
            << "}\n";

    if (!writeText(stage / "package.json", package.str(), error)) {
        std::cerr << "Error: " << error << "\n";
        return 1;
    }

    bool linkedProjectDependencies = false;
    if (!projectRoot.empty() && fs::exists(projectRoot / "node_modules" / ".bin" / "electron-builder") &&
        fs::exists(projectRoot / "node_modules" / "electron")) {
        fs::create_directory_symlink(projectRoot / "node_modules", stage / "node_modules", ec);
        if (!ec) {
            linkedProjectDependencies = true;
            std::cout << "Using the Electron dependencies already installed in " << projectRoot << "\n";
        } else {
            ec.clear();
        }
    }

    int result = 0;
    if (!linkedProjectDependencies) {
        std::cout << "[1/2] Installing the Electron build dependencies...\n";
        result = runProcess({"npm", "install", "--no-audit", "--no-fund"}, stage);
        if (result != 0) {
            std::cerr << "\nError: npm install failed with exit code " << result << ".\n"
                      << "Check your Node.js/npm version and internet connection, then retry.\n";
            return result;
        }
    }

    std::cout << "\n[2/2] Packaging the Linux application...\n";
    result = runProcess({"./node_modules/.bin/electron-builder", "--linux", target}, stage);
    if (result != 0) {
        std::cerr << "\nError: electron-builder failed with exit code " << result << ".\n";
        return result;
    }

    std::cout << "\nBuild complete. Files in: " << output << "\n";
    for (const auto& item : fs::directory_iterator(output, ec)) {
        if (ec) break;
        std::cout << "  " << item.path() << "\n";
    }
    if (options.format == "appimage") {
        std::cout << "\nRun your AppImage with:\n";
        bool found = false;
        for (const auto& item : fs::directory_iterator(output, ec)) {
            if (ec) break;
            if (item.path().extension() == ".AppImage") {
                found = true;
                std::cout << "  chmod +x \"" << item.path().string() << "\" && \"" << item.path().string() << "\"\n";
            }
        }
        if (!found) std::cout << "  No .AppImage file was found in the output folder.\n";
    }
    return 0;
}

int checkEnvironment(const char* argv0) {
    std::cout << "HTML2Exe " << VERSION << " environment check\n\n";
    const std::vector<std::pair<std::string, std::string>> checks = {
        {"g++", "g++ --version"},
        {"cmake", "cmake --version"},
        {"node", "node --version"},
        {"npm", "npm --version"}
    };
    for (const auto& check : checks) {
        const std::string command = "command -v " + check.first + " >/dev/null 2>&1";
        const int result = std::system(command.c_str());
        std::cout << (result == 0 ? "[OK]   " : "[MISS] ") << check.first << "\n";
    }
    const fs::path root = findProjectRoot(argv0);
    if (!root.empty()) {
        std::cout << "[OK]   Project files: " << root << "\n";
        std::cout << (fs::exists(root / "node_modules" / ".bin" / "electron") ? "[OK]   " : "[MISS] ")
                  << "Electron GUI dependency\n";
    } else {
        std::cout << "[MISS] Could not find the HTML2Exe project directory\n";
    }
    std::cout << "\nNote: Electron " << ELECTRON_VERSION
              << " requires a modern Node.js release (22.12.0 or newer).\n";
    return 0;
}

int launchGui(const char* argv0) {
    const fs::path root = findProjectRoot(argv0);
    if (root.empty()) {
        std::cerr << "Error: could not locate the HTML2Exe project folder.\n";
        return 1;
    }
    const fs::path electronBinary = root / "node_modules" / ".bin" / "electron";
    if (!fs::exists(electronBinary)) {
        std::cerr << "Electron is not installed. Run ./scripts/setup.sh first.\n";
        return 1;
    }
    return runProcess({electronBinary.string(), root.string()}, root);
}

} // namespace

int main(int argc, char** argv) {
#ifndef __linux__
    std::cerr << "HTML2Exe currently supports building Linux desktop apps only.\n";
    return 1;
#endif
    if (argc < 2) {
        printHelp();
        return 0;
    }

    const std::string command = argv[1];
    if (command == "help" || command == "--help" || command == "-h") {
        printHelp();
        return 0;
    }
    if (command == "version" || command == "--version") {
        std::cout << "HTML2Exe " << VERSION << "\n";
        return 0;
    }
    if (command == "check") return checkEnvironment(argv[0]);
    if (command == "gui") return launchGui(argv[0]);
    if (command == "build") {
        BuildOptions options;
        std::string error;
        if (!parseBuildOptions(argc, argv, 2, options, error)) {
            std::cerr << "Error: " << error << "\n\n";
            printHelp();
            return 2;
        }
        return buildApp(options, findProjectRoot(argv[0]));
    }

    std::cerr << "Unknown command: " << command << "\n\n";
    printHelp();
    return 2;
}
