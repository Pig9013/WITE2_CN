# -*- coding: utf-8 -*-
r"""Build the compact localized-unit-name to original-crest-name table.

The table answers one question: the engine asks for
Dat\Art\Sym\<code>\<localized name>.tga (or Airsym), and the DLL needs the
English stem back.  Three sources feed it, in descending authority:

* the scenario tables (Units.csv + OBs.csv): the engine composes the unit name
  from Name + Suffix, so those pairs are the exact strings a scenario writes;
* the dictionaries read backwards: whenever a dictionary key is exactly a crest
  stem, its translation is the name the engine shows for that crest;
* stems no dictionary spells out: the English name is split into
  "designation + arm suffix", both halves are translated, and the halves are
  joined again - which is what the engine does for names it has no entry for.

The scenario-derived entries win every conflict; a key produced by two
different stems is dropped, because the DLL matches the displayed name whole
and cannot tell which crest was meant.
"""
import csv
import json
import os
import pathlib
import struct
import sys

ROOT = pathlib.Path(__file__).resolve().parent

MAGIC = b"W2CNCR1\0"
# The DLL rejects a table with more than 50000 entries or a string over 512
# characters; MAX_ENTRIES keeps the shipped table small enough to audit.
DLL_ENTRY_LIMIT = 50000
# The table is capped at the DLL limit: the scenario, whole-name and split
# passes together stay far below it, and every entry earns its place.
MAX_ENTRIES = DLL_ENTRY_LIMIT
MAX_TEXT = 512

# Fallback arm/formation suffixes, longest first so "Guards Tank Corps" is
# never eaten by "Tank Corps".  The vocabulary is extended at build time with
# every Suffix value found in Dat\CSV\*\OBs.csv.
EXPLICIT_SUFFIXES = (
    "Guards Tank Corps", "Guards Rifle Corps", "Guards Mechanized Corps",
    "Guards Cavalry Corps", "Guards Airborne Division", "Guards Motorized Division",
    "Mechanized Corps", "Cavalry Corps", "Rifle Corps", "Tank Corps",
    "Motorized Corps", "Panzer Corps", "Mountain Corps", "Airborne Corps",
    "Army Group", "Tank Army", "Shock Army", "Guards Army", "Air Army",
    "Panzer Army", "Cavalry Army", "Air Force", "Air Fleet", "Air Command",
    "Air Corps", "Air Division", "Air Regiment", "Air Battalion", "Air Group",
    "Air Landing Division", "Flak Corps", "Flak Division", "Flak Regiment",
    "Flak Battalion", "Anti-Aircraft Regiment", "Anti-Aircraft Battalion",
    "Anti-Tank Regiment", "Anti-Tank Battalion", "Artillery Regiment",
    "Artillery Division", "Artillery Battalion", "Field Artillery Battalion",
    "Field Artillery Regiment", "Heavy Artillery Regiment", "Rocket Regiment",
    "Werfer Regiment", "Werfer Battalion", "Panzer Division", "Panzer Brigade",
    "Panzer Regiment", "Panzer Battalion", "Panzergrenadier Division",
    "Panzergrenadier Brigade", "Panzergrenadier Regiment", "Panzergrenadier Battalion",
    "Grenadier Division", "Grenadier Brigade", "Grenadier Regiment",
    "Grenadier Battalion", "Volksgrenadier Division", "Volksgrenadier Regiment",
    "Infantry Division", "Infantry Brigade", "Infantry Regiment",
    "Infantry Battalion", "Mountain Division", "Mountain Brigade",
    "Mountain Regiment", "Mountain Battalion", "Cavalry Division",
    "Cavalry Brigade", "Cavalry Regiment", "Cavalry Battalion",
    "Rifle Division", "Rifle Brigade", "Rifle Regiment", "Rifle Battalion",
    "Tank Division", "Tank Brigade", "Tank Regiment", "Tank Battalion",
    "Motorized Division", "Motorized Brigade", "Motorized Regiment",
    "Motorized Battalion", "Mechanized Division", "Mechanized Brigade",
    "Mechanized Regiment", "Mechanized Battalion", "Armored Division",
    "Armored Brigade", "Armored Regiment", "Armored Battalion",
    "Armoured Division", "Armoured Brigade", "Armoured Regiment",
    "Armoured Battalion", "Airborne Division", "Airborne Brigade",
    "Airborne Regiment", "Airborne Battalion", "Parachute Division",
    "Parachute Brigade", "Parachute Regiment", "Parachute Battalion",
    "Security Division", "Security Regiment", "Security Battalion",
    "Static Division", "Static Regiment", "Reserve Division", "Reserve Regiment",
    "Jager Division", "Jaeger Division", "Light Division", "Leichte Division",
    "Stug Brigade", "Stug Battalion", "Sturm Brigade", "Sturm Regiment",
    "Sturm Battalion", "Assault Gun Brigade", "Assault Gun Battalion",
    "Engineer Regiment", "Engineer Battalion", "Pioneer Battalion",
    "Signal Regiment", "Signal Battalion", "Reconnaissance Battalion",
    "Reconnaissance Regiment", "Recce Regiment", "Commando", "Command",
    "Division", "Brigade", "Regiment", "Battalion", "Company", "Battery",
    "Abteilung", "Army", "Corps", "Group", "Squadron", "Sqn", "Flight",
    "Wing", "Section", "Detachment", "Flotilla", "Fleet", "Force",
)

DICTIONARY_FILES = (
    "translations.json",
    "variants/zh-TW/translations.bin",
    "variants/zh-HK/translations.bin",
    "variants/zh-MO/translations.bin",
)


def game_root():
    cfg = ROOT / "settings.local.json"
    if cfg.exists():
        values = json.loads(cfg.read_text(encoding="utf-8"))
        for key in ("game_path", "install_path"):
            value = values.get(key)
            if value:
                path = pathlib.Path(value)
                if (path / "WarInTheEast2.exe").exists():
                    return path
                if (path / "runtime" / "WarInTheEast2.exe").exists():
                    return path / "runtime"
    value = os.environ.get("WITE2_GAME")
    if value and (pathlib.Path(value) / "WarInTheEast2.exe").exists():
        return pathlib.Path(value)
    raise SystemExit("game folder not found: set WITE2_GAME or mod\\settings.local.json")


def read_table(path):
    raw = path.read_bytes()
    if raw[:8] != b"W2CNMAP1":
        raise SystemExit("invalid translation map: " + str(path))
    count, = struct.unpack_from("<I", raw, 8)
    offset, result = 12, {}
    for _ in range(count):
        a, b = struct.unpack_from("<II", raw, offset)
        offset += 8
        if not a or not b or offset + (a + b) * 2 > len(raw):
            raise SystemExit("truncated translation map: " + str(path))
        key = raw[offset:offset + a * 2].decode("utf-16le")
        offset += a * 2
        value = raw[offset:offset + b * 2].decode("utf-16le")
        offset += b * 2
        result[key] = value
    if offset != len(raw):
        raise SystemExit("trailing data in translation map: " + str(path))
    return result


def load_dictionaries(payload):
    result = []
    for relative in DICTIONARY_FILES:
        path = payload / relative
        if path.suffix == ".json":
            result.append(json.loads(path.read_text(encoding="utf-8")))
        else:
            result.append(read_table(path))
    return result


def csv_rows(path):
    with path.open("r", encoding="cp1252", newline="", errors="replace") as fh:
        rows = list(csv.reader(fh))
    if not rows:
        return [], []
    head = [v.strip().lstrip("\ufeffï»¿") for v in rows[0]]
    return head, rows[1:]


def scenario_tables(game):
    """Return (name/suffix pairs, suffix vocabulary) from every scenario."""
    pairs, suffixes = set(), set()
    for scenario in (game / "Dat" / "CSV").iterdir():
        if not scenario.is_dir():
            continue
        units, obs = scenario / "Units.csv", scenario / "OBs.csv"
        if not units.exists() or not obs.exists():
            continue
        uh, ur = csv_rows(units)
        oh, obr = csv_rows(obs)
        try:
            ni, ti = uh.index("Name"), uh.index("Type")
            oi, si = oh.index("ID"), oh.index("Suffix")
        except ValueError:
            continue
        by_id = {r[oi].strip(): r[si].strip() for r in obr if len(r) > max(oi, si)}
        suffixes.update(v for v in by_id.values() if v and not v.startswith("*"))
        for row in ur[1:]:
            if len(row) <= max(ni, ti):
                continue
            name = row[ni].strip()
            if name:
                pairs.add((name, by_id.get(row[ti].strip(), "")))
    return pairs, suffixes


def crest_stems_by_folder(game):
    r"""Every .tga stem under Dat\Art\Sym and Dat\Art\Airsym, per folder."""
    stems = {}
    for folder in ("Sym", "Airsym"):
        root = game / "Dat" / "Art" / folder
        found = set()
        if root.is_dir():
            for nation in root.iterdir():
                if nation.is_dir():
                    found.update(p.stem for p in nation.glob("*.tga"))
        stems[folder] = found
    return stems


def crest_stems(game):
    stems = set()
    for found in crest_stems_by_folder(game).values():
        stems |= found
    return stems


def build_suffixes(scenario_suffixes):
    """Longest first: 'Guards Tank Corps' must win over 'Tank Corps'."""
    vocabulary = set(EXPLICIT_SUFFIXES) | set(scenario_suffixes)
    return sorted(vocabulary, key=lambda s: (-len(s), s))


def split_stem(stem, suffixes):
    for suffix in suffixes:
        if stem.endswith(" " + suffix):
            head = stem[:-len(suffix) - 1]
            if head:
                return head, suffix
    return None


def has_chinese(text):
    return any("\u3400" <= ch <= "\u9fff" or "\uf900" <= ch <= "\ufaff" for ch in text)


def scenario_mapping(pairs, stems, dictionaries):
    """Reproduce the engine name from Units.csv Name + OBs.csv Suffix."""
    mapping, collisions, covered = {}, {}, set()
    for name, suffix in pairs:
        english = name + (" " + suffix if suffix else "")
        if english not in stems:
            continue
        covered.add(english)
        for dictionary in dictionaries:
            localized_name = dictionary.get(name, name)
            localized_suffix = dictionary.get(suffix, suffix) if suffix else ""
            localized = localized_name + (" " + localized_suffix if localized_suffix else "")
            if localized == english:
                continue
            previous = mapping.get(localized)
            if previous is not None and previous != english:
                collisions.setdefault(localized, {previous}).add(english)
            else:
                mapping[localized] = english
    for key in collisions:
        mapping.pop(key, None)
    return mapping, collisions, covered


def whole_stem_names(stems, dictionaries):
    """Dictionary entries whose key is exactly a crest stem, stem -> names."""
    found = {}
    for dictionary in dictionaries:
        for stem in stems:
            value = dictionary.get(stem)
            if value and value != stem and has_chinese(value) and len(value) <= MAX_TEXT:
                names = found.setdefault(stem, [])
                if value not in names:
                    names.append(value)
    return found


def dictionary_split(stem, dictionaries):
    """Split where the dictionary itself has a suffix entry, longest first."""
    tokens = stem.split(" ")
    options = []
    for start in range(1, len(tokens)):
        suffix = " ".join(tokens[start:])
        head = " ".join(tokens[:start])
        for dictionary in dictionaries:
            if suffix not in dictionary:
                continue
            localized = dictionary.get(head, head) + " " + dictionary[suffix]
            if localized != stem and localized not in options:
                options.append(localized)
            break
        else:
            continue
        # Longest dictionary suffix wins; shorter ones are not tried.
        break
    return options


def fixed_split(stem, suffixes, dictionaries):
    split = split_stem(stem, suffixes)
    if not split:
        return []
    head, suffix = split
    options = []
    for dictionary in dictionaries:
        localized = dictionary.get(head, head) + " " + dictionary.get(suffix, suffix)
        if localized != stem and localized not in options:
            options.append(localized)
    return options


def add_reverse_whole(mapping, whole, limit):
    """Dictionary-spelled names for whole stems; scenario entries keep priority."""
    added, conflicts = 0, {}
    for stem in sorted(whole):
        for localized in whole[stem]:
            previous = mapping.get(localized)
            if previous is not None and previous != stem:
                conflicts.setdefault(localized, {previous}).add(stem)
                continue
            if previous is None:
                if len(mapping) >= limit:
                    break
                mapping[localized] = stem
                added += 1
    return added, conflicts


def add_split_fallback(mapping, stems, suffixes, dictionaries, limit):
    """Compose names for stems neither the scenarios nor the dictionaries spell."""
    added, conflicts, unresolved, deferred = 0, {}, 0, 0
    for stem in sorted(stems - set(mapping.values())):
        options = dictionary_split(stem, dictionaries)
        tier = "dictionary"
        if not options:
            options = fixed_split(stem, suffixes, dictionaries)
            tier = "fixed"
        if not options:
            unresolved += 1
            continue
        fresh = [o for o in options if o not in mapping]
        if len(mapping) + len(fresh) > limit:
            deferred += 1
            continue
        for localized in options:
            previous = mapping.get(localized)
            if previous is not None and previous != stem:
                conflicts.setdefault(localized, {previous}).add(stem)
                continue
            if previous is None:
                mapping[localized] = stem
                added += 1
        if tier == "dictionary":
            unresolved += 0
    return added, conflicts, unresolved, deferred


def main():
    game = game_root()
    payload = ROOT / "payload"
    dictionaries = load_dictionaries(payload)

    stems = crest_stems(game)
    by_folder = crest_stems_by_folder(game)
    pairs, scenario_suffixes = scenario_tables(game)
    suffixes = build_suffixes(scenario_suffixes)
    print("crest stems: %d (Sym %d, Airsym %d), unit pairs: %d, suffixes: %d"
          % (len(stems), len(by_folder["Sym"]), len(by_folder["Airsym"]),
             len(pairs), len(suffixes)))

    mapping, collisions, covered = scenario_mapping(pairs, stems, dictionaries)
    print("scenario mappings: %d (covering %d stems), ambiguous names: %d"
          % (len(mapping), len(covered), len(collisions)))
    for key, values in sorted(collisions.items()):
        print("  skipped ambiguous name: %r -> %r" % (key, sorted(values)))

    # Both spellings stay: a composed name and the dictionary's whole-name entry
    # are different keys, and the DLL matches whichever the engine displays.
    whole = whole_stem_names(stems, dictionaries)
    added_whole, whole_conflicts = add_reverse_whole(mapping, whole, MAX_ENTRIES)
    print("whole-stem reverse: added %d, conflicts %d" % (added_whole, len(whole_conflicts)))
    for key, values in sorted(whole_conflicts.items())[:10]:
        print("  scenario wins: %r -> %r" % (key, sorted(values)))

    added_split, split_conflicts, unresolved, deferred = add_split_fallback(
        mapping, stems, suffixes, dictionaries, MAX_ENTRIES)
    print("split fallback: added %d, conflicts %d, stems without name %d, deferred %d"
          % (added_split, len(split_conflicts), unresolved, deferred))
    for key, values in sorted(split_conflicts.items())[:10]:
        print("  skipped split conflict: %r -> %r" % (key, sorted(values)))

    covered_stems = {v for v in mapping.values()} & stems
    print("crest coverage: %d of %d stems (Sym %d/%d, Airsym %d/%d)"
          % (len(covered_stems), len(stems),
             len(covered_stems & by_folder["Sym"]), len(by_folder["Sym"]),
             len(covered_stems & by_folder["Airsym"]), len(by_folder["Airsym"])))
    print("entries: %d (limit %d, DLL limit %d)" % (len(mapping), MAX_ENTRIES, DLL_ENTRY_LIMIT))
    if len(mapping) > MAX_ENTRIES:
        raise SystemExit("crest map exceeds the audit limit")

    items = sorted(mapping.items())
    blob = bytearray(MAGIC + struct.pack("<I", len(items)))
    for key, value in items:
        a, b = key.encode("utf-16le"), value.encode("utf-16le")
        blob += struct.pack("<II", len(a) // 2, len(b) // 2) + a + b
    out = payload / "crest_names.bin"
    encoded = bytes(blob)
    if "--check" in sys.argv:
        if out.exists() and out.read_bytes() == encoded:
            print("Crest-name map: OK (%d entries, %d bytes)" % (len(items), len(encoded)))
            return 0
        print("Crest-name map: STALE; run python mod/build_crest_map.py")
        return 1
    out.write_bytes(encoded)
    print("Crest-name map: %d entries, %d bytes" % (len(items), len(encoded)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
