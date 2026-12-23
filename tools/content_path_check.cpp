// Linux-runnable checks for content_path.h. No Windows headers.

#include "engine/core/content_path.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace fs = std::filesystem;

static int g_fails = 0;

static void Expect(bool cond, const char* label) {
    if (cond)
        return;
    std::cerr << "FAIL: " << label << '\n';
    ++g_fails;
}

static bool SafeRom(const char* path) {
    std::string normalized;
    if (!content_path::IsSafeRomPath(path, &normalized))
        return false;
    return normalized.find('\\') == std::string::npos &&
           normalized.find("..") == std::string::npos;
}

int main() {
    Expect(SafeRom("rom/texture/sprite_demo/hp_fill.png"), "sprite path");
    Expect(SafeRom("rom/model/player/Y Bot_white.fbx"), "spaced model path");
    Expect(SafeRom("rom\\skybox\\MySkybox.dds"), "backslash rom path");

    Expect(!content_path::IsSafeRomPath("..", nullptr), "dotdot");
    Expect(!content_path::IsSafeRomPath("../rom/model/a.fbx", nullptr), "parent prefix");
    Expect(!content_path::IsSafeRomPath("rom/../../etc/passwd", nullptr), "rom parent escape");
    Expect(!content_path::IsSafeRomPath("rom/texture/../secret.png", nullptr), "mid escape");
    Expect(!content_path::IsSafeRomPath("/etc/passwd", nullptr), "absolute unix");
    Expect(!content_path::IsSafeRomPath("C:/Windows/notepad.exe", nullptr), "drive path");
    Expect(!content_path::IsSafeRomPath("rom//texture/a.png", nullptr), "empty segment");
    Expect(!content_path::IsSafeRomPath("rom/texture/a.png/", nullptr), "trailing slash");
    Expect(!content_path::IsSafeRomPath("", nullptr), "empty");
    Expect(!content_path::IsSafeRomPath("rom", nullptr), "rom alone");
    Expect(!content_path::IsSafeRomPath("ROM/texture/a.png", nullptr), "uppercase prefix");
    Expect(!content_path::IsSafeRelativePath("foo/../../bar", nullptr), "relative escape");

    Expect(std::string(content_path::kInRepoTestbedDir) == "testbed", "testbed folder name");
    Expect(content_path::IsSafeRelativePath(content_path::kInRepoTestbedDir, nullptr),
           "testbed name is safe");

    const fs::path scratch = fs::temp_directory_path() / "ivy_content_path_check";
    fs::remove_all(scratch);
    const fs::path root = scratch / "repo";
    fs::create_directories(root / "rom" / "model");
    fs::create_directories(root / "testbed" / "rom" / "scene");
    fs::create_directories(scratch / "outside");
    Expect(content_path::IsInsideDirectory(root, root / "testbed"), "testbed inside repo");
    Expect(content_path::IsInsideDirectory(root / "rom", root / "rom" / "model"),
           "model inside rom");
    Expect(!content_path::IsInsideDirectory(root, root), "root is not inside itself");
    Expect(!content_path::IsInsideDirectory(root / "rom", scratch / "outside"),
           "outside path rejected");
    Expect(!content_path::IsInsideDirectory(root, root / "missing-child"),
           "missing path rejected");
    fs::remove_all(scratch);

    const fs::path repo = scratch / "ivy-engine";
    fs::create_directories(repo / "external_content_template");
    fs::create_directories(repo / "x64" / "Debug");
    fs::create_directories(repo / "testbed" / "rom" / "scene");
    fs::create_directories(repo / "rom");
    { std::ofstream(repo / "IvyEngine.sln") << "sln"; }
    { std::ofstream(repo / "testbed" / "project.json") << "{}\n"; }
    const fs::path outside = scratch / "ExternalGame";
    fs::create_directories(outside / "rom");
    const fs::path exeDir = repo / "x64" / "Debug";
    const fs::path testbed = content_path::ResolveInRepoTestbedPath(outside, exeDir);
    Expect(testbed == fs::weakly_canonical(repo / "testbed"),
           "exe dir finds in-repo testbed while cwd is an external project");
    Expect(content_path::ContentProjectHasRom(repo / "testbed"),
           "Open Project accepts testbed because it has rom/");
    Expect(content_path::ContentProjectHasRom(repo),
           "engine root with rom/ is not rejected");
    Expect(content_path::ResolveInRepoTestbedPath(outside, scratch / "missing-exe").empty(),
           "no engine repo means no testbed");
    fs::remove(repo / "testbed" / "project.json");
    Expect(content_path::ResolveInRepoTestbedPath(exeDir, exeDir).empty(),
           "testbed without project.json is not offered");
    { std::ofstream(repo / "testbed" / "project.json") << "{}\n"; }
    fs::create_directories(scratch / "decoy" / "testbed" / "rom");
    { std::ofstream(scratch / "decoy" / "testbed" / "project.json") << "{}\n"; }
    Expect(content_path::ResolveInRepoTestbedPath(scratch / "decoy" / "testbed", exeDir)
               == fs::weakly_canonical(repo / "testbed"),
           "a testbed outside the repo is not chosen over the engine one");
    fs::remove_all(scratch);

    const fs::path linkRepo = scratch / "link-repo";
    const fs::path engineRom = linkRepo / "rom";
    const fs::path testbedRom = linkRepo / "testbed" / "rom";
    fs::create_directories(engineRom / "branding");
    fs::create_directories(engineRom / "model" / "object");
    fs::create_directories(testbedRom / "scene");
    { std::ofstream(engineRom / "branding" / "logo.txt") << "logo"; }
    { std::ofstream(engineRom / "model" / "object" / "Box.fbx") << "fbx"; }
    std::error_code linkEc;
    fs::create_directory_symlink(fs::path("..") / ".." / "rom" / "branding",
                                 testbedRom / "branding", linkEc);
    fs::create_directory_symlink(fs::path("..") / ".." / "rom" / "model",
                                 testbedRom / "model", linkEc);
    Expect(!linkEc, "symlink stands in for an NTFS junction");
    const fs::path linkedFile = testbedRom / "model" / "object" / "Box.fbx";
    const fs::path child = content_path::LexicalChildPath(linkedFile, testbedRom);
    Expect(child.generic_string() == "model/object/Box.fbx",
           "junction path stays rom/model relative to the project");
    Expect(child.generic_string().find("..") == std::string::npos, "no dotdot in browser path");
    const fs::path resolved = fs::weakly_canonical(linkedFile);
    Expect(content_path::LexicalChildPath(resolved, testbedRom).empty(),
           "resolved junction target is not a project-relative path");
    const std::string assetPath = (fs::path("rom") / child).generic_string();
    Expect(assetPath == "rom/model/object/Box.fbx", "scene reference stays rom/model/...");
    const fs::path canonicalRel = fs::relative(linkedFile, testbedRom, linkEc);
    Expect(!linkEc && canonicalRel.generic_string().find("..") != std::string::npos,
           "filesystem::relative follows the symlink and leaves the project");
    fs::remove_all(scratch);

    const fs::path project = scratch / "Game";
    const fs::path resources = scratch / "x64" / "Debug" / "resources";
    fs::create_directories(project / "rom" / "texture");
    fs::create_directories(resources / "texture");
    fs::create_directories(resources / "shader");
    fs::create_directories(resources / "font");
    { std::ofstream(project / "rom" / "texture" / "fade.png") << "project"; }
    { std::ofstream(resources / "texture" / "fade.png") << "engine"; }
    { std::ofstream(resources / "shader" / "VertexShader3D.cso") << "cso"; }
    { std::ofstream(resources / "font" / "LemonSlice.ttf") << "font"; }
    const content_path::RomRoots roots{project, resources};

    const fs::path fade = content_path::ResolveRomForRead("rom/texture/fade.png", roots);
    Expect(fade == (project / "rom" / "texture" / "fade.png").lexically_normal(),
           "project rom wins over resources");
    const fs::path shader = content_path::ResolveRomForRead("rom/shader/VertexShader3D.cso", roots);
    Expect(shader == (resources / "shader" / "VertexShader3D.cso").lexically_normal(),
           "missing project file falls back to resources");
    // Stale project copy of an engine shader: the one built with the exe still wins; a
    // package (no resources/) and a project-only shader use the project file.
    fs::create_directories(project / "rom" / "shader");
    { std::ofstream(project / "rom" / "shader" / "VertexShader3D.cso") << "old"; }
    { std::ofstream(project / "rom" / "shader" / "Custom.cso") << "own"; }
    Expect(content_path::ResolveRomForRead("rom/shader/VertexShader3D.cso", roots) == shader,
           "engine shader wins over a project copy");
    Expect(content_path::ResolveRomForRead("rom/shader/Custom.cso", roots)
               == (project / "rom" / "shader" / "Custom.cso").lexically_normal(),
           "project-only shader is found");
    Expect(content_path::ResolveRomForRead("rom/shader/VertexShader3D.cso", { project, scratch / "none" })
               == (project / "rom" / "shader" / "VertexShader3D.cso").lexically_normal(),
           "package without resources/ uses rom/shader");
    Expect(content_path::ResolveRomForRead("rom\\shader\\VertexShader3D.cso", roots) == shader,
           "backslash rom path uses the same fallback");
    Expect(content_path::ResolveRomForRead("rom/../../resources/shader/VertexShader3D.cso", roots).empty(),
           "read traversal is rejected");
    Expect(content_path::ResolveRomForRead("rom/texture/missing.png", roots).empty(),
           "missing in both roots resolves empty");

    const fs::path writePrefs = content_path::ResolveRomForWrite("rom/editor/ui_prefs.json", roots);
    Expect(writePrefs == (project / "rom" / "editor" / "ui_prefs.json").lexically_normal(),
           "writes land in the project rom");
    const fs::path writeFont = content_path::ResolveRomForWrite("rom/font/LemonSlice.ttf", roots);
    Expect(writeFont == (project / "rom" / "font" / "LemonSlice.ttf").lexically_normal(),
           "a resources-only file still writes into the project");
    Expect(content_path::LexicalChildPath(writeFont, resources).empty(),
           "write path is not a child of resources");
    Expect(content_path::ResolveRomForWrite("rom/../resources/font/LemonSlice.ttf", roots).empty(),
           "write traversal is rejected");
    Expect(content_path::ReadableFile("rom/../../resources/shader/VertexShader3D.cso", roots).empty(),
           "rom-shaped traversal is not opened as a literal path");
    Expect(content_path::WritableFile("rom/font/LemonSlice.ttf", roots) == writeFont,
           "writable helper stays on the project file");
    fs::remove_all(scratch);

    if (g_fails != 0) {
        std::cerr << g_fails << " failure(s)\n";
        return 1;
    }
    std::cout << "PASS: content path rules\n";
    return 0;
}
