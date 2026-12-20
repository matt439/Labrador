"""Atomic, deterministic ZIP archive writing shared by packaging tools."""

from __future__ import annotations

from pathlib import Path
from typing import Mapping
import zipfile

DEFAULT_ZIP_TIME: tuple[int, int, int, int, int, int] = (1980, 1, 1, 0, 0, 0)


def make_zip_info(
    name: str,
    date_time: tuple[int, int, int, int, int, int] = DEFAULT_ZIP_TIME,
    *,
    mode: int = 0o100644,
    compress_type: int = zipfile.ZIP_DEFLATED,
) -> zipfile.ZipInfo:
    """Create a reproducible ZipInfo with normalized system and permissions."""
    info = zipfile.ZipInfo(filename=name, date_time=date_time)
    info.create_system = 3
    info.external_attr = mode << 16
    info.compress_type = compress_type
    return info


def write_deterministic_zip(
    entries: Mapping[str, bytes | Path],
    destination: Path,
    date_time: tuple[int, int, int, int, int, int] = DEFAULT_ZIP_TIME,
    *,
    prefix: str = "",
    compresslevel: int = 9,
) -> None:
    """Write entries sorted by archive path via a sibling temporary file."""
    destination.parent.mkdir(parents=True, exist_ok=True)
    partial = destination.with_name(f"{destination.name}.partial")
    try:
        with zipfile.ZipFile(partial, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=compresslevel) as archive:
            for name in sorted(entries):
                content = entries[name]
                data = content.read_bytes() if isinstance(content, Path) else content
                arc_name = f"{prefix}{name}" if prefix else name
                archive.writestr(make_zip_info(arc_name, date_time), data, compresslevel=compresslevel)
        partial.replace(destination)
    except BaseException:
        if partial.exists():
            partial.unlink()
        raise
