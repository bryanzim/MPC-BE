#!/usr/bin/env python3
"""Generate cmake/mpc_targets.cmake from the Visual Studio projects in mpc-be.sln."""

from __future__ import annotations

import os
import re
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
NS = {"m": "http://schemas.microsoft.com/developer/msbuild/2003"}
SKIP_PROJECTS = {"ffmpeg", "Shaders"}
PLAYER_CONFIG = "Release"
PLAYER_PLATFORM = "x64"


def q(tag: str) -> str:
    return f"{{http://schemas.microsoft.com/developer/msbuild/2003}}{tag}"


def text(el: ET.Element | None) -> str:
    return (el.text or "").strip() if el is not None else ""


def cmake_escape(value: str) -> str:
    return value.replace("\\", "/").replace('"', '\\"')


def split_list(value: str) -> list[str]:
    parts = []
    for item in value.split(";"):
        item = item.strip()
        if not item or item.startswith("%("):
            continue
        parts.append(item)
    return parts


def condition_matches(condition: str | None, configuration: str, platform: str) -> bool:
    if not condition:
        return True
    expr = condition
    expr = expr.replace("'$(Configuration)|$(Platform)'", f"'{configuration}|{platform}'")
    expr = expr.replace("'$(Configuration)'", f"'{configuration}'")
    expr = expr.replace("'$(Platform)'", f"'{platform}'")
    expr = expr.replace("$(Configuration)", f"'{configuration}'")
    expr = expr.replace("$(Platform)", f"'{platform}'")
    expr = expr.replace("$(Configuration.Contains('Debug'))", "True" if "Debug" in configuration else "False")
    expr = expr.replace("$(Configuration.Contains('Release'))", "True" if "Release" in configuration else "False")
    expr = expr.replace("$(Configuration.Contains('Filter'))", "True" if "Filter" in configuration else "False")
    expr = expr.replace(" And ", " and ").replace(" Or ", " or ")
    expr = expr.replace(" and ", " and ").replace(" or ", " or ")
    expr = expr.replace("==", "==")
    try:
        return bool(eval(expr, {"__builtins__": {}}, {}))
    except Exception:
        return False


def resolve_path(raw: str, project_dir: Path) -> str:
    value = raw.replace("$(SolutionDir)", str(ROOT) + os.sep)
    value = value.replace("$(ProjectDir)", str(project_dir) + os.sep)
    value = value.replace("/", os.sep)
    path = Path(value)
    if not path.is_absolute():
        path = (project_dir / path).resolve()
    else:
        path = path.resolve()
    try:
        return path.relative_to(ROOT).as_posix()
    except ValueError:
        return path.as_posix()


def sln_projects() -> list[Path]:
    projects = []
    for line in (ROOT / "mpc-be.sln").read_text(encoding="utf-8", errors="replace").splitlines():
        match = re.search(r'Project\("[^"]+"\) = "[^"]+", "([^"]+\.vcxproj)"', line)
        if match:
            projects.append((ROOT / match.group(1).replace("\\", "/")).resolve())
    return projects


def project_name(tree: ET.Element, path: Path) -> str:
    for el in tree.findall("m:PropertyGroup/m:ProjectName", NS):
        if text(el):
            return text(el)
    return path.stem


def collect_link_deps(tree: ET.Element, configuration: str, platform: str) -> list[str]:
    deps: list[str] = []
    skip = {"libgcc.a", "libmingwex.a", "%(AdditionalDependencies)"}
    for group in tree.findall("m:ItemDefinitionGroup", NS):
        if not condition_matches(group.get("Condition"), configuration, platform):
            continue
        for kind in ("Link", "Lib"):
            node = group.find(f"m:{kind}", NS)
            if node is None:
                continue
            for item in split_list(text(node.find("m:AdditionalDependencies", NS))):
                if item in skip or item.startswith("%("):
                    continue
                name = item[:-4] if item.lower().endswith(".lib") else item
                if name not in deps:
                    deps.append(name)
    return deps


def collect_defines_and_includes(tree: ET.Element, project_dir: Path, configuration: str, platform: str):
    includes: list[str] = []
    defines: list[str] = []
    pch = ""
    pch_mode = ""
    warning_off = False
    disable_warnings: list[str] = []
    nominmax = True
    for group in tree.findall("m:PropertyGroup", NS):
        if not condition_matches(group.get("Condition"), configuration, platform):
            continue
        if text(group.find("m:NOMINMAX", NS)).lower() == "false":
            nominmax = False
    for group in tree.findall("m:ItemDefinitionGroup", NS):
        if not condition_matches(group.get("Condition"), configuration, platform):
            continue
        compile_el = group.find("m:ClCompile", NS)
        if compile_el is None:
            continue
        includes.extend(split_list(text(compile_el.find("m:AdditionalIncludeDirectories", NS))))
        defines.extend(split_list(text(compile_el.find("m:PreprocessorDefinitions", NS))))
        pch_file = text(compile_el.find("m:PrecompiledHeaderFile", NS))
        if pch_file:
            pch = pch_file
        pch_use = text(compile_el.find("m:PrecompiledHeader", NS))
        if pch_use:
            pch_mode = pch_use
        warning = text(compile_el.find("m:WarningLevel", NS))
        if warning == "TurnOffAllWarnings":
            warning_off = True
        disable_warnings.extend(split_list(text(compile_el.find("m:DisableSpecificWarnings", NS))))
        extra = text(compile_el.find("m:AdditionalOptions", NS))
        extra_tokens = extra.replace('"', " ").split()
        index = 0
        while index < len(extra_tokens):
            token = extra_tokens[index]
            if token == "/D" and index + 1 < len(extra_tokens):
                defines.append(extra_tokens[index + 1])
                index += 2
                continue
            if token.startswith("/D") and token != "/D":
                defines.append(token[2:])
            index += 1
    resolved_includes = []
    for item in includes:
        resolved_includes.append(resolve_path(item if item != "." else str(project_dir), project_dir))
    return {
        "includes": list(dict.fromkeys(resolved_includes)),
        "defines": list(dict.fromkeys(defines)),
        "pch": pch,
        "pch_mode": pch_mode,
        "warning_off": warning_off,
        "disable_warnings": list(dict.fromkeys(disable_warnings)),
        "nominmax": nominmax,
    }


def file_excluded(item: ET.Element, configuration: str, platform: str) -> bool:
    excluded = item.find("m:ExcludedFromBuild", NS)
    if excluded is None:
        return False
    if not excluded.get("Condition"):
        return text(excluded).lower() == "true"
    if condition_matches(excluded.get("Condition"), configuration, platform):
        return text(excluded).lower() != "false"
    return False


def parse_project(path: Path) -> dict:
    tree = ET.parse(path).getroot()
    project_dir = path.parent
    name = project_name(tree, path)
    use_mfc = False
    config_type = "StaticLibrary"
    for group in tree.findall("m:PropertyGroup", NS):
        if group.get("Label") == "Configuration" or group.find("m:ConfigurationType", NS) is not None:
            if not condition_matches(group.get("Condition"), PLAYER_CONFIG, PLAYER_PLATFORM) and group.get("Condition"):
                # Keep the first matching configuration type for player builds.
                if "Filter" in (group.get("Condition") or ""):
                    continue
            ctype = text(group.find("m:ConfigurationType", NS))
            if ctype:
                config_type = ctype
            mfc = text(group.find("m:UseOfMfc", NS))
            if mfc.lower() == "static":
                use_mfc = True
    imports_ax = any("ax_filters.props" in (imp.get("Project") or "") for imp in tree.findall("m:Import", NS))
    player = collect_defines_and_includes(tree, project_dir, PLAYER_CONFIG, PLAYER_PLATFORM)
    player_x86 = collect_defines_and_includes(tree, project_dir, PLAYER_CONFIG, "Win32")
    filter_cfg = collect_defines_and_includes(tree, project_dir, "Release Filter", PLAYER_PLATFORM)
    player["link_deps"] = collect_link_deps(tree, PLAYER_CONFIG, PLAYER_PLATFORM)
    filter_cfg["link_deps"] = collect_link_deps(tree, "Release Filter", PLAYER_PLATFORM)

    sources = []
    skip_pch = []
    file_defines = {}
    resources = []
    ax_resources = []
    def_file = ""
    for item in tree.findall("m:ItemGroup/m:ClCompile", NS):
        include = item.get("Include")
        if not include:
            continue
        rel = resolve_path(include, project_dir)
        player_excluded = file_excluded(item, PLAYER_CONFIG, PLAYER_PLATFORM)
        if not player_excluded:
            sources.append(rel)
        pch = text(item.find("m:PrecompiledHeader", NS))
        if pch == "NotUsing":
            skip_pch.append(rel)
        defs = split_list(text(item.find("m:PreprocessorDefinitions", NS)))
        if defs:
            file_defines[rel] = defs
    for item in tree.findall("m:ItemGroup/m:ResourceCompile", NS):
        include = item.get("Include")
        if not include:
            continue
        rel = resolve_path(include, project_dir)
        if file_excluded(item, PLAYER_CONFIG, PLAYER_PLATFORM):
            ax_resources.append(rel)
        else:
            resources.append(rel)
    for item in tree.findall("m:ItemGroup/m:None", NS):
        include = item.get("Include") or ""
        if include.lower().endswith(".def"):
            def_file = resolve_path(include, project_dir)
    refs = []
    for item in tree.findall("m:ItemGroup/m:ProjectReference", NS):
        include = item.get("Include")
        if not include:
            continue
        ref_path = Path(resolve_path(include, project_dir))
        abs_ref = (ROOT / ref_path).resolve() if not Path(ref_path).is_absolute() else Path(ref_path)
        if abs_ref.exists():
            ref_tree = ET.parse(abs_ref).getroot()
            refs.append(project_name(ref_tree, abs_ref))
        else:
            refs.append(Path(include).stem)

    target_ext = ""
    for group in tree.findall("m:PropertyGroup", NS):
        if "Filter" in (group.get("Condition") or "") and text(group.find("m:TargetExt", NS)):
            target_ext = text(group.find("m:TargetExt", NS))

    extra_x86_defines = [d for d in player_x86["defines"] if d not in player["defines"]]
    extra_x64_defines = [d for d in player["defines"] if d not in player_x86["defines"]]
    if imports_ax:
        use_mfc = True
        if not player["pch"]:
            player["pch"] = "stdafx.h"
            player["pch_mode"] = "Use"
        for extra in (resolve_path("$(SolutionDir)include", project_dir), resolve_path("$(SolutionDir)src", project_dir)):
            if extra not in player["includes"]:
                player["includes"].append(extra)
    project_include = project_dir.relative_to(ROOT).as_posix()
    if project_include not in player["includes"]:
        player["includes"].insert(0, project_include)

    return {
        "name": name,
        "path": path.relative_to(ROOT).as_posix(),
        "dir": project_dir.relative_to(ROOT).as_posix(),
        "config_type": config_type,
        "use_mfc": use_mfc,
        "imports_ax": imports_ax,
        "sources": sources,
        "skip_pch": skip_pch,
        "file_defines": file_defines,
        "resources": resources,
        "ax_resources": ax_resources,
        "def_file": def_file,
        "refs": refs,
        "link_deps": player["link_deps"],
        "includes": player["includes"],
        "defines": [d for d in player["defines"] if d and d not in extra_x64_defines],
        "x64_defines": extra_x64_defines,
        "x86_defines": extra_x86_defines,
        "pch": player["pch"] if player["pch"] else "",
        "warning_off": player["warning_off"],
        "disable_warnings": player["disable_warnings"],
        "nominmax": player["nominmax"],
        "target_ext": target_ext or (".ax" if imports_ax else ""),
        "filter_defines": filter_cfg["defines"],
    }


def emit_list(name: str, values: list[str], indent: str = "    ") -> str:
    if not values:
        return f"{indent}# {name}: none\n"
    lines = [f"{indent}{cmake_escape(v)}" for v in values]
    return "\n".join(lines) + "\n"


def generate() -> str:
    projects = []
    names = {}
    for path in sln_projects():
        parsed_name = path.stem
        if parsed_name in SKIP_PROJECTS or path.stem in SKIP_PROJECTS:
            continue
        info = parse_project(path)
        if info["name"] in SKIP_PROJECTS:
            continue
        projects.append(info)
        names[info["name"]] = info

    out = []
    out.append("# Generated by cmake/generate_from_vcxproj.py. Do not edit by hand.\n")
    out.append("set(MPCBE_GENERATED_TARGETS)\n\n")

    for info in projects:
        name = info["name"]
        ident = re.sub(r"[^A-Za-z0-9_]", "_", name)
        out.append(f"# {info['path']}\n")
        out.append(f"set({ident}_SOURCES\n{emit_list('sources', info['sources'])})\n")
        kind = "STATIC"
        out.append(f"add_library({name} {kind} ${{{ident}_SOURCES}})\n")
        out.append(f"list(APPEND MPCBE_GENERATED_TARGETS {name})\n")
        if info["includes"]:
            joined = " ".join(f'"${{MPCBE_ROOT}}/{p}"' if not Path(p).is_absolute() else f'"{p}"' for p in info["includes"])
            # includes were stored relative to ROOT when possible
            inc_args = []
            for p in info["includes"]:
                if re.match(r"^[A-Za-z]:/", p) or p.startswith("/"):
                    inc_args.append(f'"{p}"')
                else:
                    inc_args.append(f'"${{MPCBE_ROOT}}/{p}"')
            out.append(f"target_include_directories({name} PUBLIC {' '.join(inc_args)})\n")
        if info["defines"]:
            defs = " ".join(info["defines"])
            out.append(f"target_compile_definitions({name} PRIVATE {defs})\n")
        if info["x64_defines"]:
            defs = " ".join(info["x64_defines"])
            out.append(f"target_compile_definitions({name} PRIVATE $<$<EQUAL:${{CMAKE_SIZEOF_VOID_P}},8>:{defs}>)\n")
        if info["x86_defines"]:
            defs = " ".join(info["x86_defines"])
            out.append(f"target_compile_definitions({name} PRIVATE $<$<EQUAL:${{CMAKE_SIZEOF_VOID_P}},4>:{defs}>)\n")
        if not info["nominmax"]:
            out.append(f"target_compile_definitions({name} PRIVATE MPCBE_KEEP_MINMAX)\n")
        if info["warning_off"]:
            out.append(f"mpc_third_party_warnings({name})\n")
        else:
            out.append(f"mpc_first_party_warnings({name})\n")
        if info["disable_warnings"]:
            flags = " ".join(f"/wd{w}" for w in info["disable_warnings"] if w.isdigit())
            if flags:
                out.append(f"target_compile_options({name} PRIVATE {flags})\n")
        if info["use_mfc"]:
            out.append(f"mpc_use_mfc({name})\n")
        else:
            out.append(f"mpc_unicode({name})\n")
        if info["pch"]:
            pch_path = info["pch"]
            # Prefer a header that exists in the project directory.
            candidate = Path(info["dir"]) / Path(pch_path).name
            if (ROOT / candidate).exists():
                pch_rel = candidate.as_posix()
            else:
                found = list((ROOT / info["dir"]).rglob(Path(pch_path).name))
                pch_rel = found[0].relative_to(ROOT).as_posix() if found else (Path(info["dir"]) / pch_path).as_posix()
            out.append(f'mpc_use_pch({name} "${{MPCBE_ROOT}}/{pch_rel}")\n')
            if info["skip_pch"]:
                skips = " ".join(f'"${{MPCBE_ROOT}}/{p}"' for p in info["skip_pch"])
                out.append(f"mpc_skip_pch({skips})\n")
        for src, defs in info["file_defines"].items():
            joined = ";".join(defs)
            out.append(
                f'set_source_files_properties("${{MPCBE_ROOT}}/{src}" PROPERTIES COMPILE_DEFINITIONS "{joined}")\n'
            )
        refs = [r for r in info["refs"] if r != "ffmpeg"]
        if "ffmpeg" in info["refs"]:
            refs.append("ffmpeg")
        if refs:
            out.append(f"target_link_libraries({name} PUBLIC {' '.join(refs)})\n")
        out.append(f"mpc_set_output_dirs({name})\n\n")

        if info["imports_ax"]:
            ax = f"{name}_ax"
            ax_sources = list(info["sources"])
            # Filter DLLs compile the same translation units plus resources.
            out.append(f"add_library({ax} SHARED ${{{ident}_SOURCES}}")
            if info["ax_resources"]:
                for rc in info["ax_resources"]:
                    out.append(f' "${{MPCBE_ROOT}}/{rc}"')
            if info["def_file"]:
                out.append(f' "${{MPCBE_ROOT}}/{info["def_file"]}"')
            out.append(")\n")
            out.append(f"list(APPEND MPCBE_AX_TARGETS {ax})\n")
            out.append(f"set_target_properties({ax} PROPERTIES OUTPUT_NAME {name} SUFFIX \".ax\" PREFIX \"\")\n")
            if info["includes"]:
                inc_args = []
                for p in info["includes"]:
                    if re.match(r"^[A-Za-z]:/", p) or p.startswith("/"):
                        inc_args.append(f'"{p}"')
                    else:
                        inc_args.append(f'"${{MPCBE_ROOT}}/{p}"')
                out.append(f"target_include_directories({ax} PRIVATE {' '.join(inc_args)})\n")
            ax_defs = ["REGISTER_FILTER", "_USRDLL", "_AFX_NO_MFC_CONTROLS_IN_DIALOGS"]
            out.append(f"target_compile_definitions({ax} PRIVATE {' '.join(ax_defs)})\n")
            if info["defines"]:
                defs = " ".join(d for d in info["defines"] if d != "_LIB")
                if defs:
                    out.append(f"target_compile_definitions({ax} PRIVATE {defs})\n")
            if info["x64_defines"]:
                defs = " ".join(info["x64_defines"])
                out.append(f"target_compile_definitions({ax} PRIVATE $<$<EQUAL:${{CMAKE_SIZEOF_VOID_P}},8>:{defs}>)\n")
            if info["warning_off"]:
                out.append(f"mpc_third_party_warnings({ax})\n")
            else:
                out.append(f"mpc_first_party_warnings({ax})\n")
            if info["use_mfc"] or info["imports_ax"]:
                out.append(f"mpc_use_mfc({ax})\n")
            if info["pch"]:
                pch_path = info["pch"]
                candidate = Path(info["dir"]) / Path(pch_path).name
                pch_rel = candidate.as_posix() if (ROOT / candidate).exists() else (Path(info["dir"]) / pch_path).as_posix()
                out.append(f'mpc_use_pch({ax} "${{MPCBE_ROOT}}/{pch_rel}")\n')
                if info["skip_pch"]:
                    skips = " ".join(f'"${{MPCBE_ROOT}}/{p}"' for p in info["skip_pch"])
                    out.append(f"mpc_skip_pch({skips})\n")
            ax_refs = []
            for ref in info["refs"]:
                ax_refs.append(ref)
            if ax_refs:
                out.append(f"target_link_libraries({ax} PRIVATE {' '.join(ax_refs)} mpc_mingw_runtime)\n")
            else:
                out.append(f"target_link_libraries({ax} PRIVATE mpc_mingw_runtime)\n")
            out.append(f"mpc_configure_shared({ax})\n")
            out.append("if(NOT MPCBE_BUILD_AX_FILTERS)\n")
            out.append(f"    set_target_properties({ax} PROPERTIES EXCLUDE_FROM_ALL TRUE)\n")
            out.append("endif()\n\n")

    player = names.get("mpc-be")
    if player:
        ident = "mpc_be"
        out.append("# Player application\n")
        out.append(f"add_executable(mpc-be WIN32 ${{{ident}_SOURCES}}")
        for rc in player["resources"]:
            out.append(f' "${{MPCBE_ROOT}}/{rc}"')
        out.append(")\n")
        # The library loop already emitted mpc-be as a static library because the
        # project ConfigurationType is Application. Replace that mistake below.
    return "".join(out), projects


def main() -> None:
    content, projects = generate()
    # The first pass treated every project as a library, including mpc-be.
    # Rewrite the generated file with an explicit application target.
    lines = ["# Generated by cmake/generate_from_vcxproj.py. Do not edit by hand.\n",
             "set(MPCBE_GENERATED_TARGETS)\n",
             "set(MPCBE_AX_TARGETS)\n\n"]
    player = None
    for info in projects:
        if info["name"] == "mpc-be":
            player = info
            continue
        name = info["name"]
        ident = re.sub(r"[^A-Za-z0-9_]", "_", name)
        lines.append(f"# {info['path']}\n")
        lines.append(f"set({ident}_SOURCES\n")
        for src in info["sources"]:
            lines.append(f'    "${{MPCBE_ROOT}}/{src}"\n')
        lines.append(")\n")
        lines.append(f"add_library({name} STATIC ${{{ident}_SOURCES}})\n")
        lines.append(f"list(APPEND MPCBE_GENERATED_TARGETS {name})\n")
        if info["includes"]:
            inc_args = []
            for p in info["includes"]:
                if re.match(r"^[A-Za-z]:/", p):
                    inc_args.append(f'"{p}"')
                else:
                    inc_args.append(f'"${{MPCBE_ROOT}}/{p}"')
            lines.append(f"target_include_directories({name} PRIVATE {' '.join(inc_args)})\n")
        lines.append(f'target_include_directories({name} PRIVATE "${{MPCBE_ROOT}}/include" "${{MPCBE_ROOT}}/src" "${{MPCBE_ROOT}}")\n')
        if info["nominmax"]:
            lines.append(f"target_compile_definitions({name} PRIVATE NOMINMAX)\n")
        common_defines = [d for d in info["defines"] if d not in {"WIN32", "NDEBUG", "_DEBUG", "DEBUG"}]
        if common_defines:
            lines.append(f"target_compile_definitions({name} PRIVATE {' '.join(common_defines)})\n")
        if info["x64_defines"]:
            filtered = [d for d in info["x64_defines"] if d not in {"NDEBUG"}]
            if filtered:
                lines.append(
                    "target_compile_definitions("
                    + name
                    + " PRIVATE "
                    + " ".join(f"$<$<EQUAL:${{CMAKE_SIZEOF_VOID_P}},8>:{d}>" for d in filtered)
                    + ")\n"
                )
        if info["x86_defines"]:
            lines.append(
                "target_compile_definitions("
                + name
                + " PRIVATE "
                + " ".join(f"$<$<EQUAL:${{CMAKE_SIZEOF_VOID_P}},4>:{d}>" for d in info["x86_defines"])
                + ")\n"
            )
        if info["warning_off"] or "/ExtLib/" in info["path"] or info["path"].startswith("src/ExtLib/"):
            lines.append(f"mpc_third_party_warnings({name})\n")
        else:
            lines.append(f"mpc_first_party_warnings({name})\n")
        if info["disable_warnings"]:
            flags = " ".join(f"/wd{w}" for w in info["disable_warnings"] if w.isdigit())
            if flags:
                lines.append(f"target_compile_options({name} PRIVATE {flags})\n")
        if info["use_mfc"]:
            lines.append(f"mpc_use_mfc({name})\n")
        else:
            lines.append(f"mpc_unicode({name})\n")
        # CMake force-includes the PCH header. pngpriv.h rejects a second inclusion.
        # lcms2 mixes C and C++ flags, which makes a shared Clang PCH unusable.
        pch_name = Path(info["pch"]).name.lower() if info["pch"] else ""
        use_pch = bool(info["pch"]) and pch_name not in {"pngpriv.h", "lcms2_internal.h"}
        if use_pch:
            candidate = Path(info["dir"]) / Path(info["pch"]).name
            if (ROOT / candidate).exists():
                pch_rel = candidate.as_posix()
            else:
                found = list((ROOT / info["dir"]).rglob(Path(info["pch"]).name))
                pch_rel = found[0].relative_to(ROOT).as_posix() if found else (Path(info["dir"]) / info["pch"]).as_posix()
            lines.append(f'mpc_use_pch({name} "${{MPCBE_ROOT}}/{pch_rel}")\n')
            if info["skip_pch"]:
                for src in info["skip_pch"]:
                    lines.append(f'mpc_skip_pch("${{MPCBE_ROOT}}/{src}")\n')
        for src, defs in info["file_defines"].items():
            cleaned = [d for d in defs if not d.startswith("%(")]
            if cleaned:
                lines.append(
                    f'set_property(SOURCE "${{MPCBE_ROOT}}/{src}" APPEND PROPERTY COMPILE_DEFINITIONS {" ".join(cleaned)})\n'
                )
        refs = [ref for ref in info["refs"] if ref not in {"Shaders", "shaders"}]
        refs.extend(info["link_deps"])
        if refs:
            lines.append(f"target_link_libraries({name} PUBLIC {' '.join(refs)})\n")
        if name in {"MpaDecFilter", "MPCVideoDec"}:
            lines.append(f"target_link_libraries({name} PUBLIC mpc_codec_libs)\n")
        lines.append(f"mpc_set_output_dirs({name})\n\n")

        if info["imports_ax"]:
            ax = f"{name}_ax"
            lines.append(f"add_library({ax} SHARED ${{{ident}_SOURCES}}")
            for rc in info["ax_resources"]:
                lines.append(f' "${{MPCBE_ROOT}}/{rc}"')
            if info["def_file"]:
                lines.append(f' "${{MPCBE_ROOT}}/{info["def_file"]}"')
            lines.append(")\n")
            lines.append(f"list(APPEND MPCBE_AX_TARGETS {ax})\n")
            lines.append(f'set_target_properties({ax} PROPERTIES OUTPUT_NAME "{name}" SUFFIX ".ax" PREFIX "")\n')
            lines.append(f'target_include_directories({ax} PRIVATE "${{MPCBE_ROOT}}/include" "${{MPCBE_ROOT}}/src" "${{MPCBE_ROOT}}")\n')
            if info["includes"]:
                inc_args = []
                for p in info["includes"]:
                    inc_args.append(f'"${{MPCBE_ROOT}}/{p}"' if not re.match(r"^[A-Za-z]:/", p) else f'"{p}"')
                lines.append(f"target_include_directories({ax} PRIVATE {' '.join(inc_args)})\n")
            lines.append(f"target_compile_definitions({ax} PRIVATE REGISTER_FILTER _USRDLL _AFX_NO_MFC_CONTROLS_IN_DIALOGS)\n")
            if info["nominmax"]:
                lines.append(f"target_compile_definitions({ax} PRIVATE NOMINMAX)\n")
            extra = [d for d in common_defines if d != "_LIB"]
            if extra:
                lines.append(f"target_compile_definitions({ax} PRIVATE {' '.join(extra)})\n")
            if info["warning_off"] or info["path"].startswith("src/ExtLib/"):
                lines.append(f"mpc_third_party_warnings({ax})\n")
            else:
                lines.append(f"mpc_first_party_warnings({ax})\n")
            lines.append(f"mpc_use_mfc({ax})\n")
            if use_pch:
                candidate = Path(info["dir"]) / Path(info["pch"]).name
                pch_rel = candidate.as_posix() if (ROOT / candidate).exists() else (Path(info["dir"]) / info["pch"]).as_posix()
                lines.append(f'mpc_use_pch({ax} "${{MPCBE_ROOT}}/{pch_rel}")\n')
                if info["skip_pch"]:
                    for src in info["skip_pch"]:
                        lines.append(f'mpc_skip_pch("${{MPCBE_ROOT}}/{src}")\n')
            ax_refs = [ref for ref in info["refs"] if ref not in {"Shaders", "shaders"}]
            ax_refs.append("mpc_mingw_runtime")
            if name in {"MpaDecFilter", "MPCVideoDec"}:
                ax_refs.append("mpc_codec_libs")
            lines.append(f"target_link_libraries({ax} PRIVATE {' '.join(ax_refs)})\n")
            lines.append(f"mpc_configure_shared({ax})\n")
            lines.append("if(NOT MPCBE_BUILD_AX_FILTERS)\n")
            lines.append(f"    set_target_properties({ax} PROPERTIES EXCLUDE_FROM_ALL TRUE)\n")
            lines.append("endif()\n\n")

    if player is None:
        raise SystemExit("mpc-be project was not found")
    lines.append("set(mpc_be_SOURCES\n")
    for src in player["sources"]:
        lines.append(f'    "${{MPCBE_ROOT}}/{src}"\n')
    for rc in player["resources"]:
        lines.append(f'    "${{MPCBE_ROOT}}/{rc}"\n')
    lines.append(")\n")
    lines.append("add_executable(mpc-be WIN32 ${mpc_be_SOURCES})\n")
    lines.append('target_include_directories(mpc-be PRIVATE "${MPCBE_ROOT}/include" "${MPCBE_ROOT}/src" "${MPCBE_ROOT}" "${MPCBE_ROOT}/src/apps/mplayerc")\n')
    if player["includes"]:
        inc_args = [f'"${{MPCBE_ROOT}}/{p}"' if not re.match(r"^[A-Za-z]:/", p) else f'"{p}"' for p in player["includes"]]
        lines.append(f"target_include_directories(mpc-be PRIVATE {' '.join(inc_args)})\n")
    lines.append("mpc_first_party_warnings(mpc-be)\n")
    lines.append("target_compile_definitions(mpc-be PRIVATE NOMINMAX)\n")
    lines.append("mpc_use_mfc(mpc-be)\n")
    pch_rel = "src/apps/mplayerc/stdafx.h"
    lines.append(f'mpc_use_pch(mpc-be "${{MPCBE_ROOT}}/{pch_rel}")\n')
    refs = [ref for ref in player["refs"] if ref not in {"Shaders", "shaders"}]
    refs.extend(player["link_deps"])
    refs.extend(["mpc_mingw_runtime", "mpc_codec_libs"])
    lines.append(f"target_link_libraries(mpc-be PRIVATE {' '.join(refs)})\n")
    lines.append("mpc_configure_player(mpc-be)\n")

    (ROOT / "cmake" / "mpc_targets.cmake").write_text("".join(lines), encoding="utf-8")
    print(f"Wrote cmake/mpc_targets.cmake with {len(projects)} projects")


if __name__ == "__main__":
    main()
