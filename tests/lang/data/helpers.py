"""Helpers for the python interop language tests."""
import numpy as np


def score(xs: list[float], n: int) -> float:
    xs = np.asarray(xs, dtype=float)
    return float(xs[-n:].mean() - xs.mean())


def zscores(xs: list[float]) -> list[float]:
    a = np.asarray(xs, dtype=float)
    return list((a - a.mean()) / a.std())


def spread(xs: list[float]) -> tuple[float, float]:
    return float(min(xs)), float(max(xs))


def label(x: float) -> str:
    return "high" if x > 105 else "low"


def combine(a, b):
    return [a + b, a * b]


def boom():
    raise ValueError("bad input from python")


def square_all(xs: list[float]) -> list[float]:
    return [x * x for x in xs]
