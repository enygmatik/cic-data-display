"""Reported engine ECU candidates, for offline identification and CSV filtering."""
import argparse
from dataclasses import dataclass
import re

# Signal numbers of the engine reader. Boost requires a relative value in the log.
NAMES = {0: "RPM", 1: "coolant", 2: "oil", 9: "intake", 12: "exhaust", 32: "boost"}
BASE = frozenset({0, 1, 2, 9})
TURBO = BASE | {32}
DIESEL = TURBO | {12}


@dataclass(frozen=True)
class Profile:
    family: str
    ecu: str
    signals: frozenset[int]

    def describe(self):
        available = ", ".join(name for code, name in NAMES.items() if code in self.signals)
        return f"{self.family} / {self.ecu} · {available}"


# Derived from the ECU inventory linked in docs/vehicle-data.md.
# Only primary engine ECUs. Each key is a full identity, never a chassis guess.
PROFILES = {}


def register(family, ecu, signals, variant, indexes):
    protocol = "KWP" if variant else "UDS"
    for index in indexes.split():
        key = protocol, "12", variant, index
        if key in PROFILES:
            raise ValueError(f"Duplicate ECU identity: {key}")
        PROFILES[key] = Profile(family, ecu, signals)


# Diesel. Variant and diagnostic index are hex strings, including leading zeros.
register("M57N2", "D60M57A0", DIESEL, "4C52", "0060")
register("M57N2", "D62M57A0", DIESEL, "4C53", "0050")
register("M57N2", "D62M57B0", DIESEL, "4C53", "0010 0011 0012 0020 0030")
register("M57TUE2US", "D73N57C0", DIESEL, "5744", "0030")
register("M57", "D60M57D0", DIESEL, "4C52", "0010 0011 0020")
register("M47 TU2", "D60M47A0", DIESEL, "4C50", "0010 0011 0012 0020 0021 0030 0031")
register("M47 TU2", "D60M47A0", DIESEL, "4C51", "0010 0011 0012 0020 0021 0022")
register("N47", "D70N47A0", DIESEL, "5741", "0010 0011")
register("N47", "D70N47B0", DIESEL, "5741", "0020")
register("N47", "D71N47A0", DIESEL, "5742", "0010 0011 0030")
register("N47", "D71N47B0", DIESEL, "5742", "0020")
register("N47", "D71N47C0", DIESEL, "5742", "0040 0060")
register("N47", "D71N47D0", DIESEL, "5742", "0050")
register("N47", "D72N47B0", DIESEL, "5745", "0010")
register("N47", "D72N47B0", DIESEL, "5A5A", "0020")
register("N47", "D73N47A0", DIESEL, "5859", "0020")
register("N57", "D73N57B0", DIESEL, "5744", "0010")
register("N57", "D73N57D0", DIESEL, "5859", "0010")

# UDS uses the F150 index alone in addition to protocol and address.
register("N47", "D72N47A0", DIESEL, "", "0F1740 0F18A0")
register("N47", "D73N57E0", DIESEL, "", "0F17B4")
register("N47", "D70BX7A0", DIESEL, "", "0F1F90")
register("N57", "D73N57A0", DIESEL, "", "0F10A0")
register("N57", "D73N57E0", DIESEL, "", "0F17B0 0F17B8 0F17BC 0F1EF0")
register("N57", "D72N47A0", DIESEL, "", "0F1920")
register("N57", "D70BX7A0", DIESEL, "", "0F1FA0")
register("N47/N57", "D75BX7A0", DIESEL, "", "0F1F70 0F1F80")

# Petrol. Shared variants use the conservative intersection of available readings.
register("N43", "MSD80N43", BASE, "3636", "0000 0010")
register("N43", "MSD80N43", BASE, "5450", "0000 0010")
register("N46", "MEV17N46", BASE, "3144", "0000 0001")
register("N51", "MSV80", BASE, "3637", "0000")
register("N51/N52K", "MSV80", BASE, "4D57", "0000")
register("N52", "MSV70", BASE, "3334", "0000 0100")
register("N52", "MSV90", BASE, "", "0F13E0")
register("N53/N54", "MSD80", BASE, "3333", "0000")
register("N53/N54", "MSD80", BASE, "4131", "0000")
register("N54", "MSD87", TURBO, "", "0F1370")
register("N55", "MEVD17KW", TURBO, "4D56", "0001")
register("N55", "MEVD176K", TURBO, "4D56", "0002")
register("N55", "MEVD176K", TURBO, "5951", "0001")
register("N55", "MEVD172", TURBO, "", "0F13F0")
register("N20", "MEVD174K", TURBO, "3233", "0001")
register("N20", "MEVD174K", TURBO, "5A4A", "0001")
register("N20", "MEVD1724", TURBO, "", "0F1810")
register("N13", "MEVD1725", TURBO, "", "0F17F0")
register("N63", "MSD85", BASE, "3939", "0001")
register("N63", "MSD85L6", BASE, "", "0F1090")
register("S63", "MSD85", BASE, "3938", "0001")
register("S65", "MSS60", BASE - {1}, "4A5A", "0000")


def lookup(protocol, address, variant, index):
    key = tuple(field.upper() for field in (protocol, address, variant, index))
    protocol, address, variant, index = key
    if protocol == "KWP" and not re.fullmatch("[0-9A-F]{4}", variant):
        raise ValueError("KWP requires a four-digit hex variant")
    if protocol == "KWP" and not re.fullmatch("[0-9A-F]{4}", index):
        raise ValueError("KWP requires a four-digit hex diagnostic index")
    if protocol == "UDS" and (variant or not re.fullmatch("[0-9A-F]{6}", index)):
        return None
    return PROFILES.get(key)


def identity_arguments(parser):
    for field in ("protocol", "address", "variant", "index"):
        parser.add_argument("--" + field, default="")


def selected(args):
    profile = lookup(args.protocol, args.address, args.variant, args.index)
    if profile is None:
        raise ValueError("Unknown engine ECU. Check protocol, address, variant and index.")
    return profile


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--list", action="store_true")
    identity_arguments(parser)
    args = parser.parse_args()
    if args.list:
        print("Protocol Address Variant Index  Engine / controller · potential signals")
        for (protocol, address, variant, index), profile in sorted(PROFILES.items()):
            print(f"{protocol:8} {address:7} {variant or '-':7} {index:6} {profile.describe()}")
    else:
        try:
            print(selected(args).describe())
        except ValueError as exc:
            parser.error(str(exc))
    print("Offline candidates only. Live acquisition is disabled.")
