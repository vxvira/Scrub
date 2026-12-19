"""Annotated functions for `scrub_worker.py --describe` tests. Never imported by the tests, only parsed."""
from __future__ import annotations

from typing import Any, Dict, List, Literal, Optional, Sequence, Tuple, Union

import numpy as np
import numpy.typing as npt
import pandas as pd


def plain(a: int, b: float, c: bool, d: str) -> float:
    """First line of the docstring.

    More text."""
    return 0.0


def unannotated(a, b=3, *rest, key="x", **extra):
    return a


def arrays(xs: np.ndarray, ys: npt.NDArray[np.float64], zs: npt.NDArray[np.int64], ws: "np.ndarray[Any, np.dtype[np.bool_]]") -> np.ndarray:
    return xs


def lists(a: list[float], b: List[int], c: list[str], d: Sequence[bool], e: list[list[float]], f: list) -> list[float]:
    return a


def tuples(a: tuple[float, int], b: Tuple[str, bool]) -> tuple[float, int]:
    return (0.0, 0)


def variadic_tuple(a: tuple[float, ...]) -> tuple[int, ...]:
    return a


def optionals(a: Optional[float], b: float | None, c: Union[int, None], d: Union[int, float], e: int | str, f: Union[int, float, None] = None) -> Optional[int]:
    return None


def frames(df: pd.DataFrame, s: pd.Series) -> pd.DataFrame:
    return df


def dicts(d: dict, e: Dict[str, float], f: Any) -> dict:
    return d


def literals(mode: Literal["a", "b"], n: Literal[1, 2], flag: Literal[True]) -> Literal["ok"]:
    return "ok"


def numpy_scalars(a: np.float64, b: np.int32, c: np.bool_, d: np.str_) -> np.floating:
    return a


def returns_none(a: int) -> None:
    return None


def defaults(a: float = 1.5, b: str = "x", c: list[float] | None = None, d: int = -3) -> float:
    return a


def forward_ref(a: "float", b: "list[int]", c: "Undefined.Thing") -> "tuple[float, int]":
    return (0.0, 0)


def kwonly(x: float, *, scale: float = 1.0, offset: int = 0) -> float:
    return x


def posonly(a: int, b: int = 2, /, c: int = 3) -> int:
    return a


def a_generator(n: int) -> list[int]:
    yield n


async def an_async(n: int) -> int:
    return n


def _private(x: int) -> int:
    return x


class NotAFunction:
    def method(self, x: float) -> float:
        return x
