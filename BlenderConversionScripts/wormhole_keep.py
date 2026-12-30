"""Keeps pictures that take long to compute in the temporary folder, for the
generator of the track Wormhole."""

import functools
import hashlib
import inspect
import tempfile
from pathlib import Path

import numpy as np

import trackkit as tk

tk.noise = functools.lru_cache(maxsize=None)(tk.noise)      # the same clouds are used often


def kept(*needs):
    """Decorator for a function that returns one or more arrays. It is only called
    again if its source or that of needs (functions, constants) has changed."""
    def wrap(f):
        @functools.wraps(f)
        def g(*a, **b):
            text = [inspect.getsource(x) if inspect.isfunction(x) else repr(x) for x in (f, *needs)]
            text += [getattr(x, "__name__", repr(x)) for x in a] + [repr(sorted(b.items()))]
            key = hashlib.sha1("\n".join(text).encode()).hexdigest()[:20]
            file = Path(tempfile.gettempdir()) / "wormhole_pictures" / f"{f.__name__}_{key}.npz"
            if file.exists():
                with np.load(file) as d:
                    out = tuple(d[k] / 255.0 for k in d.files)
            else:
                out = f(*a, **b)
                out = out if isinstance(out, tuple) else (out,)
                file.parent.mkdir(exist_ok=True)
                np.savez(file, *((np.clip(x, 0, 1) * 255 + 0.5).astype(np.uint8) for x in out))
            return out if len(out) > 1 else out[0]
        return g
    return wrap
