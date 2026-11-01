"""Verify the MASTER 10.6 mobile-lighting-balance APK and packaged policy.

Usage: python tools/verify_master106_apk.py --apk <APK> --output-dir <evidence>
Only sanitized, fixed check codes and public package metadata enter the report.
The verifier deliberately compares the archive with the current completed stage;
run it before beginning another cook/stage operation.
"""
from __future__ import annotations

import argparse
import configparser
import datetime
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import xml.etree.ElementTree as ET
import zipfile


ROOT = Path(__file__).resolve().parents[1]
WORKER = "https://dominonline-multiplayer-staging.poslandika.workers.dev"
SUPABASE = "https://hlqwjmijgnodkrzsabpm.supabase.co"
POLICY = "dominonline_network_security_config"


class VerificationFailure(Exception):
    """The exception text is a fixed diagnostic code, never external output."""


def require(value: object, code: str) -> None:
    if not value:
        raise VerificationFailure(code)


def digest(stream) -> str:
    hasher = hashlib.sha256()
    for block in iter(lambda: stream.read(1024 * 1024), b""):
        hasher.update(block)
    return hasher.hexdigest().upper()


def filehash(path: Path) -> str:
    require(path.is_file(), "required_file_missing")
    with path.open("rb") as stream:
        return digest(stream)


def native_build_id(stream) -> str:
    """GNU build IDs survive Android symbol stripping; diagnostic strings may not."""
    stream.seek(0)
    header = stream.read(65536)
    require(header[:6] == b"\x7fELF\x02\x01", "native_build_id_elf_invalid")
    phoff = struct.unpack_from("<Q", header, 32)[0]
    entsize, count = struct.unpack_from("<HH", header, 54)
    require(entsize >= 56 and phoff + entsize * count <= len(header), "native_note_headers_invalid")
    for index in range(count):
        position = phoff + entsize * index
        if struct.unpack_from("<I", header, position)[0] != 4:  # PT_NOTE
            continue
        offset = struct.unpack_from("<Q", header, position + 8)[0]
        size = struct.unpack_from("<Q", header, position + 32)[0]
        require(size <= 1024 * 1024, "native_note_size_invalid")
        stream.seek(offset)
        notes = stream.read(size)
        require(len(notes) == size, "native_note_truncated")
        cursor = 0
        while cursor + 12 <= len(notes):
            namesize, descsize, kind = struct.unpack_from("<III", notes, cursor)
            cursor += 12
            name = notes[cursor:cursor + namesize]
            cursor += (namesize + 3) & ~3
            description = notes[cursor:cursor + descsize]
            cursor += (descsize + 3) & ~3
            require(cursor <= len(notes), "native_note_record_invalid")
            if name.rstrip(b"\0") == b"GNU" and kind == 3 and description:
                return description.hex().upper()
    raise VerificationFailure("native_gnu_build_id_missing")


def command(args: list[str | Path], code: str, timeout: int = 180) -> str:
    result = subprocess.run([str(arg) for arg in args], capture_output=True,
                            timeout=timeout, check=False)
    require(result.returncode == 0, code)
    return result.stdout.decode("utf-8", errors="replace")


def sdk_tools() -> tuple[Path, Path, Path, Path]:
    candidates = [os.environ.get("ANDROID_HOME"), os.environ.get("ANDROID_SDK_ROOT"),
                  str(Path(os.environ.get("LOCALAPPDATA", "")) / "Android/Sdk"),
                  "D:/Game/Android/Sdk"]
    for candidate in filter(None, candidates):
        buildtools = Path(candidate) / "build-tools"
        if not buildtools.is_dir():
            continue
        for version in sorted(buildtools.iterdir(), key=lambda p: p.name, reverse=True):
            aapt, align, signer = (version / "aapt.exe", version / "zipalign.exe",
                                    version / "lib/apksigner.jar")
            if all(path.is_file() for path in (aapt, align, signer)):
                javahome = Path(os.environ.get("JAVA_HOME", "")) / "bin/java.exe"
                java = str(javahome) if javahome.is_file() else shutil.which("java")
                require(java, "java_tool_missing")
                return aapt, align, signer, Path(java)
    raise VerificationFailure("android_build_tools_missing")


def xmltree(text: str) -> ET.Element:
    """Parse aapt's compiled-XML tree, including typed booleans/resource IDs."""
    stack: list[tuple[int, ET.Element]] = []
    root = None
    for line in text.splitlines():
        match = re.match(r"(\s*)E: ([^\s(]+)", line)
        if match:
            indent = len(match[1])
            element = ET.Element(match[2])
            while stack and stack[-1][0] >= indent:
                stack.pop()
            if stack:
                stack[-1][1].append(element)
            else:
                require(root is None, "compiled_xml_multiple_roots")
                root = element
            stack.append((indent, element))
            continue
        match = re.match(r"\s*A: ([^=(]+)(?:\(0x[0-9a-fA-F]+\))?=(.*)", line)
        if match and stack:
            name, raw = match[1].strip().split(":")[-1], match[2].strip()
            quoted = re.match(r'"([^\"]*)"', raw)
            if quoted:
                value = quoted[1]
            elif "(type 0x12)" in raw:
                value = "false" if raw.endswith("0x0") else "true"
            else:
                value = raw.split()[0]
            stack[-1][1].set(name, value)
            continue
        match = re.match(r'\s*(?:T|C): "([^\"]*)"', line)
        if match and stack:
            stack[-1][1].text = (stack[-1][1].text or "") + match[1]
    require(root is not None, "compiled_xml_root_missing")
    return root


def extract_float(pattern: str, text: str, code: str) -> float:
    m = re.search(pattern, text)
    require(m is not None, code)
    return float(m.group(1))


def verify(apk: Path, output: Path, result: dict) -> None:
    checks = result["checks"]
    require(apk.is_file(), "apk_missing")
    result.update(apk=str(apk), bytes=apk.stat().st_size, sha256=filehash(apk))
    aapt, align, signer, java = sdk_tools()
    badging = command([aapt, "dump", "badging", apk], "aapt_badging_failed")
    for expression in (r"package: name='com\.poslandika\.dominonline' versionCode='1' versionName='1\.0\.0-beta\.1'",
                       r"sdkVersion:'26'", r"targetSdkVersion:'36'", r"application-debuggable",
                       r"native-code: 'arm64-v8a'\s*(?:\r?\n|$)",
                       r"launchable-activity: name='com\.epicgames\.unreal\.SplashActivity'"):
        require(re.search(expression, badging), "apk_metadata_mismatch")
    for permission in ("android.permission.INTERNET", "android.permission.ACCESS_NETWORK_STATE"):
        require("name='" + permission + "'" in badging, "android_network_permission_missing")
    checks["packageMetadata"] = "PASS"
    result.update(package="com.poslandika.dominonline", versionCode=1, versionName="1.0.0-beta.1",
                  configuration="Development", minSdk=26, targetSdk=36, abi="arm64-v8a",
                  debuggable=True)
    command([java, "-jar", signer, "verify", "--verbose", apk], "apk_signature_invalid")
    checks["apkSignature"] = "PASS"
    command([align, "-c", "-P", "16", "4", apk], "apk_zip_alignment_invalid")
    checks["zipAlignment16KiB"] = "PASS"

    manifest = xmltree(command([aapt, "dump", "xmltree", apk, "AndroidManifest.xml"],
                               "apk_manifest_decode_failed"))
    application = manifest.find("application")
    require(application is not None, "android_application_missing")
    require(application.get("usesCleartextTraffic") == "false", "android_cleartext_not_disabled")
    policy_id = application.get("networkSecurityConfig", "")
    require(re.fullmatch(r"@0x[0-9a-fA-F]+", policy_id), "android_network_policy_unbound")
    resources = command([aapt, "dump", "resources", apk], "android_resources_decode_failed")
    require(re.search(r"resource\s+" + re.escape(policy_id[1:]) + r"\s+[^\s]+:xml/" + POLICY + r"\b",
                      resources, re.IGNORECASE), "android_network_policy_reference_mismatch")

    with zipfile.ZipFile(apk) as archive:
        require(archive.testzip() is None, "apk_crc_invalid")
        checks["apkZipCRC"] = "PASS"
        policy_paths = [name for name in archive.namelist()
                        if re.fullmatch(r"res/xml(?:-[^/]+)?/" + POLICY + r"\.xml", name)]
        require(policy_paths, "android_network_policy_resource_missing")
        for resource in policy_paths:
            policy = xmltree(command([aapt, "dump", "xmltree", apk, resource],
                                     "android_network_policy_decode_failed"))
            require(policy.tag == "network-security-config", "android_network_policy_root_invalid")
            base = policy.find("base-config")
            require(base is not None and base.get("cleartextTrafficPermitted") == "false",
                    "android_base_policy_not_tls_only")
            require(base.find("./trust-anchors/certificates[@src='system']") is not None,
                    "android_system_trust_missing")
            require(all(node.get("src") == "system" for node in policy.iter("certificates")),
                    "android_non_system_trust_present")
            require(not list(policy.iter("pin-set")) and not list(policy.iter("debug-overrides")),
                    "android_tls_policy_unreviewed_override")
            require(all(node.get("cleartextTrafficPermitted") != "true" for node in policy.iter()),
                    "android_policy_allows_cleartext")
            for host in (WORKER.split("//")[1], SUPABASE.split("//")[1]):
                domains = [(config, domain) for config in policy.iter("domain-config")
                           for domain in config.findall("domain") if (domain.text or "").strip() == host]
                require(domains, "android_staging_domain_missing")
                require(all(config.get("cleartextTrafficPermitted") == "false" and
                            domain.get("includeSubdomains") == "false" for config, domain in domains),
                        "android_staging_domain_policy_invalid")
        checks["packagedAndroidNetworkSecurity"] = "PASS"
        result["androidNetworkPolicyResources"] = policy_paths

        native = [name for name in archive.namelist() if name.startswith("lib/") and name.endswith(".so")]
        require(native and all(name.split("/")[1] == "arm64-v8a" for name in native), "apk_abi_mismatch")
        for name in native:
            with archive.open(name) as stream:
                elf = stream.read(65536)
            require(elf[:6] == b"\x7fELF\x02\x01" and struct.unpack_from("<H", elf, 18)[0] == 183,
                    "native_not_arm64_elf64")
            phoff = struct.unpack_from("<Q", elf, 32)[0]
            entsize, count = struct.unpack_from("<HH", elf, 54)
            require(entsize >= 56 and phoff + entsize * count <= len(elf), "native_program_headers_invalid")
            for index in range(count):
                position = phoff + index * entsize
                if struct.unpack_from("<I", elf, position)[0] == 1:
                    offset, address = struct.unpack_from("<QQ", elf, position + 8)
                    alignment = struct.unpack_from("<Q", elf, position + 48)[0]
                    require(alignment >= 16384 and offset % 16384 == address % 16384,
                            "native_load_alignment_invalid")
        checks["nativeArm64And16KiBLoadAlignment"] = "PASS"
        result["nativeLibraries"] = native
        with archive.open("lib/arm64-v8a/libUnreal.so") as stream:
            packaged_build_id = native_build_id(stream)
        with (ROOT / "Binaries/Android/Dominonline-arm64.so").open("rb") as stream:
            require(packaged_build_id == native_build_id(stream), "native_build_id_differs_from_fresh_binaries")
        checks["nativeBuildIdMatchesFreshBinaries"] = "PASS"
        result["nativeBuildId"] = packaged_build_id
        markers = {
            "developmentQAWidget": "DominoDevPanelWidget",
            "developmentQATrigger": "TemporaryDevTrigger",
            "compiledStagingWorker": WORKER,
            "compiledStagingSupabase": SUPABASE,
            "compiledMobileSeatedFill": "MobileSeatedFill",
            "compiledMobileWrapFill": "MobileLeftWrapFill",
        }
        variants = {name: [value.encode("ascii"), value.encode("utf-16le")]
                    for name, value in markers.items()}
        found = {name: False for name in markers}
        overlap = max(len(needle) for needles in variants.values() for needle in needles)
        with archive.open("lib/arm64-v8a/libUnreal.so") as stream:
            tail = b""
            for chunk in iter(lambda: stream.read(1024 * 1024), b""):
                chunk = tail + chunk
                for name, needles in variants.items():
                    found[name] = found[name] or any(needle in chunk for needle in needles)
                tail = chunk[-overlap:]
        require(all(found.values()), "required_native_marker_missing")
        checks.update({name: "PASS" for name in markers})
        with archive.open("assets/main.obb.png") as stream:
            embedded_hash = digest(stream)

    stage = ROOT / "Saved/StagedBuilds/Android_ASTC"
    obb = stage.with_suffix(".obb")
    require(embedded_hash == filehash(obb), "embedded_obb_differs_from_fresh_stage")
    checks["embeddedObbMatchesFreshStage"] = "PASS"
    result["embeddedObbSha256"] = embedded_hash
    require(result["sha256"] == filehash(ROOT / "Binaries/Android/Dominonline-arm64.apk"),
            "archive_differs_from_binaries")
    checks["archiveMatchesBinaries"] = "PASS"
    with zipfile.ZipFile(obb) as archive:
        require(archive.testzip() is None, "obb_crc_invalid")
        containers = [name for name in archive.namelist()
                      if name.startswith("Dominonline/Content/Paks/") and
                      Path(name).suffix in (".pak", ".ucas", ".utoc")]
        require("Dominonline/Content/Paks/Dominonline-Android_ASTC.pak" in containers,
                "packaged_game_pak_missing")
        for name in containers:
            with archive.open(name) as stream:
                require(digest(stream) == filehash(stage / name), "packaged_container_differs_from_stage")
    checks["packagedContainersMatchStage"] = "PASS"
    result["packagedContainers"] = containers

    cook_manifest = stage / "Manifest_UFSFiles_Android.txt"
    text = cook_manifest.read_text(encoding="utf-8-sig")
    for asset in ("CafeGameplay_V2", "SM_M100_SugarDish", "M_M100_CrystallineSugar", "T_M100_SugarGrain",
                  "A_V2_Idle_Young", "A_V2_Idle_Mature", "A_V2_Idle_Elder",
                  "UI/V2/Fonts/Stitch/FF_Stitch_Heading", "UI/V2/Fonts/Stitch/FF_Stitch_Body"):
        require(asset in text.replace("\\", "/"), "required_cooked_asset_missing")
    checks["stitchFontsAndGameplayAssetsCooked"] = "PASS"

    engine = Path(os.environ.get("UE_ENGINE_ROOT", r"C:\Program Files\Epic Games\UE_5.8"))
    unrealpak = engine / "Engine/Binaries/Win64/UnrealPak.exe"
    require(unrealpak.is_file(), "unrealpak_missing")
    certificate_path = "Engine/Content/Certificates/ThirdParty/cacert.pem"
    require(certificate_path in text.replace("\\", "/"), "native_ca_bundle_not_in_stage_manifest")
    packaged_certificates = output / "PackagedCertificates"
    packaged_certificates.mkdir(exist_ok=True)
    packaged_certificate = packaged_certificates / certificate_path
    if packaged_certificate.is_file():
        packaged_certificate.unlink()
    pak = stage / "Dominonline/Content/Paks/Dominonline-Android_ASTC.pak"
    command([unrealpak, pak, "-Extract", packaged_certificates, "-Filter=*" + certificate_path],
            "packaged_native_ca_bundle_extract_failed")
    require(packaged_certificate.is_file(), "packaged_native_ca_bundle_missing")
    known_certificate = engine / "Engine/Content/Certificates/ThirdParty/cacert.pem"
    known_certificate_hash = filehash(known_certificate)
    require(filehash(packaged_certificate) == known_certificate_hash, "packaged_native_ca_bundle_mismatch")
    checks["packagedNativeCaBundleMatchesEngine"] = "PASS"
    result["nativeCaBundle"] = {"packagedPath": certificate_path, "sha256": known_certificate_hash,
                              "bytes": packaged_certificate.stat().st_size,
                              "comparedWith": str(known_certificate)}
    extracted = output / "PackagedConfig"
    extracted.mkdir(exist_ok=True)
    config_paths = ("Android/AndroidGame.ini", "Android/AndroidEngine.ini", "DefaultInput.ini", "DefaultEngine.ini")
    for config_path in config_paths:
        previous = extracted / "Dominonline/Config" / config_path
        if previous.is_file():
            previous.unlink()
        command([unrealpak, pak, "-Extract", extracted, "-Filter=*/Config/" + config_path],
                "packaged_config_extract_failed")
    config = extracted / "Dominonline/Config/Android/AndroidGame.ini"
    require(config.is_file(), "packaged_android_game_config_missing")
    config_text = config.read_text(encoding="utf-8-sig")
    require(re.search(r"(?m)^\s*Environment\s*=\s*Staging\s*$", config_text) and
            re.search(r"(?m)^\s*BaseUrl\s*=\s*" + re.escape(WORKER) + r"\s*$", config_text),
            "packaged_staging_configuration_mismatch")
    checks["packagedStagingConfiguration"] = "PASS"
    parsed = {}
    for config_path in config_paths:
        path = extracted / "Dominonline/Config" / config_path
        require(path.is_file(), "required_packaged_ini_missing")
        ini = configparser.ConfigParser(strict=False, interpolation=None)
        ini.optionxform = str
        ini.read_string(path.read_text(encoding="utf-8-sig"))
        parsed[config_path] = ini
    for name in ("DefaultInput.ini", "DefaultEngine.ini"):
        require(parsed[name].get("/Script/Engine.InputSettings", "bShowVirtualJoystick", fallback="").lower() == "false"
                and parsed[name].get("/Script/Engine.InputSettings", "DefaultTouchInterface", fallback="").lower() == "none",
                "packaged_virtual_joystick_policy_mismatch")
    checks["packagedVirtualJoystickDisabled"] = "PASS"
    android = parsed["Android/AndroidEngine.ini"]
    require(android.get("/Script/Engine.NetworkSettings", "n.VerifyPeer", fallback="").lower() == "true"
            and android.get("SSL", "bUsePlatformProvidedCertificates", fallback="").lower() == "true"
            and android.get("LwsWebSocket", "bDisableCertValidation", fallback="").lower() == "false",
            "packaged_native_tls_policy_mismatch")
    checks["packagedNativeTlsVerification"] = "PASS"

    exposure_header = ROOT / "Source/Dominonline/DominoPremiumTablePresentation.h"
    exposure_cpp = ROOT / "Source/Dominonline/DominoCafeEnvironmentV2.cpp"
    character_cpp = ROOT / "Source/Dominonline/DominoCharacterPresentation.cpp"
    controller = ROOT / "Source/Dominonline/DominoPlayerController.cpp"
    header_text = exposure_header.read_text(encoding="utf-8-sig")
    cpp_text = exposure_cpp.read_text(encoding="utf-8-sig")
    mobile_bias = extract_float(r"MobileExposureBias\s*=\s*([+-]?(?:[0-9]+\.?[0-9]*|\.[0-9]+))f\s*;", header_text, "mobile_bias_missing")
    min_lum = extract_float(r"ExposureMinLuminance\s*=\s*([0-9]+\.?[0-9]*|\.[0-9]+)f\s*;", header_text, "min_lum_missing")
    max_lum = extract_float(r"ExposureMaxLuminance\s*=\s*([0-9]+\.?[0-9]*|\.[0-9]+)f\s*;", header_text, "max_lum_missing")
    low_pct = extract_float(r"ExposureHistogramLowPercent\s*=\s*([0-9]+\.?[0-9]*|\.[0-9]+)f\s*;", header_text, "low_pct_missing")
    high_pct = extract_float(r"ExposureHistogramHighPercent\s*=\s*([0-9]+\.?[0-9]*|\.[0-9]+)f\s*;", header_text, "high_pct_missing")
    key_lumens = extract_float(r"MobileTableFillLumens\s*=\s*([0-9]+\.?[0-9]*|\.[0-9]+)f\s*;", header_text, "key_lumens_missing")
    seated_lumens = extract_float(r"MobileSeatedFillLumens\s*=\s*([0-9]+\.?[0-9]*|\.[0-9]+)f\s*;", header_text, "seated_lumens_missing")
    wrap_lumens = extract_float(r"MobileSideWrapFillLumens\s*=\s*([0-9]+\.?[0-9]*|\.[0-9]+)f\s*;", header_text, "wrap_lumens_missing")

    require(-0.5 <= mobile_bias <= 1.2
            and 0.01 <= min_lum <= 0.1
            and max_lum >= 12.0
            and 40.0 <= low_pct < high_pct <= 96.0
            and 400.0 <= key_lumens <= 1400.0
            and seated_lumens >= 150.0
            and wrap_lumens >= 100.0
            and "AutoExposureMethod = EAutoExposureMethod::AEM_Histogram" in cpp_text
            and "AutoExposureMethod = EAutoExposureMethod::AEM_Manual" not in cpp_text
            and "SetIntensityUnits(ELightUnits::Lumens)" in cpp_text
            and "LuminanceToEV100" in cpp_text
            and "AutoExposureApplyPhysicalCameraExposure = false" in cpp_text
            and "MobileSeatedFill" in cpp_text
            and "MobileLeftWrapFill" in cpp_text
            and "MobileRightWrapFill" in cpp_text,
            "mobile_lighting_balance_source_policy_mismatch")

    require(android.get("/Script/Engine.RendererSettings", "r.MobileHDR", fallback="").lower() == "true"
            and android.get("/Script/Engine.RendererSettings", "r.Mobile.Forward.EnableLocalLights", fallback="") == "1"
            and android.get("ConsoleVariables", "r.Mobile.EyeAdaptation", fallback="") == "1"
            and android.get("ConsoleVariables", "r.EyeAdaptationQuality", fallback="") == "2",
            "packaged_mobile_exposure_renderer_policy_mismatch")
    checks["packagedMobileExposureRendererPolicy"] = "PASS"
    require("ActivateTouchInterface(nullptr)" in controller.read_text(encoding="utf-8-sig"),
            "touch_interface_source_policy_mismatch")
    checks["mobileLightingBalanceAndTouchSourceAudit"] = "PASS"
    result["sourceAudit"] = {
        "scope": "Source and binary policy only; physical Android runtime remains UNTESTED",
        "method": "Histogram",
        "histogramLowPercent": low_pct,
        "histogramHighPercent": high_pct,
        "mobileExposureBias": mobile_bias,
        "minLuminance": min_lum,
        "maxLuminance": max_lum,
        "mobileTableFillLumens": key_lumens,
        "mobileSeatedFillLumens": seated_lumens,
        "mobileSideWrapFillLumens": wrap_lumens,
        "files": {str(path.relative_to(ROOT)): filehash(path)
                  for path in (exposure_header, exposure_cpp, character_cpp, controller)},
    }
    result["stagingWorker"] = WORKER
    result["stagingSupabase"] = SUPABASE
    result["status"] = "PASS"


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--apk", required=True, type=Path)
    parser.add_argument("--output-dir", required=True, type=Path)
    args = parser.parse_args()
    output = args.output_dir.resolve()
    output.mkdir(parents=True, exist_ok=True)
    result = {"status": "BLOCKED", "utc": datetime.datetime.now(datetime.timezone.utc).isoformat(),
              "checks": {}, "failureCode": "", "deviceInstallation": "UNTESTED",
              "deviceHttpsWssHandshake": "UNTESTED", "authenticatedGameplay": "UNTESTED"}
    try:
        verify(args.apk.resolve(), output, result)
    except VerificationFailure as error:
        result["failureCode"] = str(error)
    except subprocess.TimeoutExpired:
        result["failureCode"] = "verification_tool_timeout"
    except (OSError, zipfile.BadZipFile, KeyError, ValueError, struct.error, configparser.Error):
        result["failureCode"] = "verification_input_or_tool_error"
    report = output / "apk-verification.json"
    report.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(result, indent=2))
    return 0 if result["status"] == "PASS" else 1


if __name__ == "__main__":
    sys.exit(main())
