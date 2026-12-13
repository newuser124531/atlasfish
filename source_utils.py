"""Path validation shared by source preparation and verification."""
from pathlib import Path, PurePosixPath


def checked(root, name):
    """Resolve a relative source path without traversing links or Git metadata."""
    relative = PurePosixPath(name)
    if (relative.is_absolute() or not relative.parts
            or '..' in relative.parts or '.git' in relative.parts):
        raise ValueError('Unsafe source path')
    target = Path(root)
    for part in relative.parts:
        target /= part
        if target.is_symlink():
            raise ValueError('Linked source path')
    return target
