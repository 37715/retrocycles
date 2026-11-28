"""Check the actual exported dart meshes, independently of their generator.

Wrong dimensions alter the bike's apparent collision footprint. Open/reversed
faces break reflected culling; shared corners erase the intended flat normals.
Run after generate_assets.py --models. No native client or GL context needed.
"""
from collections import Counter
from pathlib import Path
import math

ROOT = Path(__file__).resolve().parents[3]
NAMES = ('cycle_body.mod', 'cycle_front.mod', 'cycle_rear.mod')


def load(path):
    vertices, faces = {}, []
    for line in path.read_text().splitlines():
        values = line.split()
        if not values:
            continue
        if values[0] == 'v':
            vertices[int(values[1])] = tuple(map(float, values[2:5]))
        elif values[0] == 'f':
            faces.append(tuple(map(int, values[1:4])))
    return vertices, faces


def bounds(points):
    return tuple((min(p[i] for p in points), max(p[i] for p in points)) for i in range(3))


def subtract(a, b):
    return tuple(x-y for x, y in zip(a, b))


def cross(a, b):
    return (a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0])


def verify():
    original = []
    for name, offset in zip(NAMES, ((0, 0, 0), (1.84, 0, .43), (0, 0, .73))):
        vertices, _ = load(ROOT/'models'/name)
        original.extend(tuple(p[i]+offset[i] for i in range(3)) for p in vertices.values())
    meshes = [load(ROOT/'native/light/assets/models'/name) for name in NAMES]
    combined = [p for vertices, _ in meshes for p in vertices.values()]
    expected, actual = bounds(original), bounds(combined)
    for axis in range(3):
        for side in range(2):
            assert abs(expected[axis][side]-actual[axis][side]) < 1e-5, (
                f'Wrong dart extent: axis {axis}, expected {expected}, got {actual}')

    for name, (vertices, faces) in zip(NAMES, meshes):
        assert vertices and faces, f'{name}: empty mesh'
        assert all(math.isfinite(v) for p in vertices.values() for v in p), f'{name}: non-finite vertex'
        uses = Counter(index for face in faces for index in face)
        assert set(uses) == set(vertices) and max(uses.values()) == 1, f'{name}: corners must retain flat normals'
        edges, directed = Counter(), Counter()
        volume = 0
        for face in faces:
            a, b, c = (vertices[index] for index in face)
            normal = cross(subtract(b, a), subtract(c, a))
            assert sum(v*v for v in normal) > 1e-14, f'{name}: degenerate triangle'
            volume += sum(a[i]*cross(b, c)[i] for i in range(3))/6
            for start, end in ((a, b), (b, c), (c, a)):
                edges[tuple(sorted((start, end)))] += 1
                directed[start, end] += 1
        assert all(count == 2 for count in edges.values()), f'{name}: open or non-manifold edge'
        assert all(directed[end, start] == count for (start, end), count in directed.items()), f'{name}: inconsistent face winding'
        assert volume > 0, f'{name}: inward-facing mesh'
        print(f'{name}: {len(faces)} flat triangles; closed, outward winding; volume={volume:.5f}')

    shell, inset = meshes[0], meshes[1]
    front = [p for p in shell[0].values() if p[0] > actual[0][1]-.2]
    assert bounds(front)[1][1]-bounds(front)[1][0] < .15, 'Dart nose is too broad to indicate direction'
    panel_area = 0
    for face in inset[1]:
        a, b, c = (inset[0][index] for index in face)
        panel_area += max(0, cross(subtract(b, a), subtract(c, a))[2])/2
    assert panel_area > .50, 'Coloured inset is too small to read from the gameplay camera'
    assert sum(len(faces) for _, faces in meshes) <= 320, 'Vehicle lost its low-poly geometry budget'
    print(f'PASS: same original bounds {actual}; inset top area={panel_area:.4f}; all three meshes use static body coordinates')


if __name__ == '__main__':
    verify()
