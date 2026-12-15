"""Portable identifiers used by both the publisher and the installer wrappers."""
import re
import unicodedata


DEMO_DIGEST = "b38f2dd906b07412783ca8f986f2ab2c2cef0d2561dd032deb239e154a5c6fa7"


def validate_metadata(pack_id, name, version):
    if (not isinstance(pack_id, str) or len(pack_id) > 64 or not re.fullmatch(r"[a-z0-9]+(?:-[a-z0-9]+)*", pack_id)
            or re.fullmatch(r"con|prn|aux|nul|com[1-9]|lpt[1-9]", pack_id)):
        raise ValueError("Use a portable lowercase pack ID, e.g. glass-studio")
    if (not isinstance(name, str) or not 1 <= len(name) <= 128 or name.strip() != name
            or any(unicodedata.category(c) in {"Cc", "Zl", "Zp"} for c in name)):
        raise ValueError("Use a one-line display name between 1 and 128 characters")
    if (not isinstance(version, str) or not re.fullmatch(r"(?:0|[1-9][0-9]{0,4})(?:\.(?:0|[1-9][0-9]{0,4})){2}", version)
            or any(int(part) > 65535 for part in version.split("."))):
        raise ValueError("Use a version such as 1.0.0, with components between 0 and 65535")
