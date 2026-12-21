# Writes the notices of the code of others in a module of Qt: name, version, copyright and license of each part, as
# the qt_attribution.json files in the module's source list them.
#   qt-notices.py <source archive of the module> <file to write>
import json
import posixpath
import sys
import tarfile


def text_of(value):
    return "\n".join(value) if isinstance(value, list) else value or ""


def read(archive_name, wanted):
    with tarfile.open(archive_name) as archive:
        return {member.name: archive.extractfile(member).read().decode("utf-8", "replace")
                for member in archive if member.isfile() and wanted(member.name)}


source, notices = sys.argv[1:]
# only the code of the libraries, not of the tests and the build
lists = read(source, lambda name: name.split("/")[1] == "src" and name.endswith("/qt_attribution.json"))
parts = []
for name, content in sorted(lists.items()):
    # Qt breaks lines inside the strings
    found = json.loads(content, strict=False)
    for part in found if isinstance(found, list) else [found]:
        files = part.get("LicenseFiles") or part.get("LicenseFile") or []
        files = [files] if isinstance(files, str) else files
        parts.append((part, [posixpath.normpath(posixpath.join(posixpath.dirname(name), file)) for file in files]))
texts = read(source, {file for _, files in parts for file in files}.__contains__)
with open(notices, "w", encoding="utf-8") as out:
    out.write("The code of others in the source of Qt, as Qt lists it. Not all of it is in every release.\n"
              "The license texts that are not here are in the files named by the license, in the same folder.\n")
    for part, files in parts:
        out.write("\n" + "=" * 78 + f"\n{part['Name']} {part.get('Version', '')}".rstrip() + "\n")
        out.write(f"License: {part['LicenseId']}\n{text_of(part.get('Copyright'))}\n")
        for file in files:
            # a file that Qt names has to be there
            out.write(f"\n{texts[file].strip()}\n")
