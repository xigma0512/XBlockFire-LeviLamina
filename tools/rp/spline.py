"""A smooth curve for animation keys, used by gen_gun_anim.py and gen_rp.py."""


def spline(keys, t):
    """A smooth curve through the keys (cubic Hermite); it stops only at the first and the last one."""
    slopes = [[0.0] * (len(keys[0]) - 1)]
    slopes += [[(d - b) / (after[0] - before[0]) for b, d in zip(before[1:], after[1:])] for before, after in zip(keys, keys[2:])]
    slopes.append(slopes[0])
    for i, (a, b) in enumerate(zip(keys, keys[1:])):
        if t <= b[0]:
            h = b[0] - a[0]
            u = (t - a[0]) / h
            return [(1 + 2 * u) * (1 - u) ** 2 * x + u * (1 - u) ** 2 * h * m + u * u * (3 - 2 * u) * y - u * u * (1 - u) * h * n
                    for x, y, m, n in zip(a[1:], b[1:], slopes[i], slopes[i + 1])]
    return list(keys[-1][1:])
