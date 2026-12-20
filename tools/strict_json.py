"""Strict JSON object-pairs hook rejecting duplicate keys."""

from __future__ import annotations

from typing import Callable


def make_unique_object_hook(
    error_type: type[Exception],
    message_prefix: str = "duplicate JSON key",
) -> Callable[[list[tuple[str, object]]], dict[str, object]]:
    """Return an object_pairs_hook that raises `error_type` on duplicate keys."""

    def unique_object(pairs: list[tuple[str, object]]) -> dict[str, object]:
        result: dict[str, object] = {}
        for key, value in pairs:
            if key in result:
                raise error_type(f"{message_prefix}: {key}")
            result[key] = value
        return result

    return unique_object
