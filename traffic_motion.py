"""Arc-length sampling of the mapped lanes. Python owns vehicle motion."""
import math
from bisect import bisect_right

from traffic_map import bridge_height

GROUND = 0.055


def upper_deck(a, b):
    return a.decks[b] == "bridge"


def deck_height(a, b, t):
    deck = a.decks[b]
    if deck == "bridge":
        return bridge_height(a.y + (b.y - a.y) * t)
    if deck == "ring":
        return 0.28
    if deck == "parking":
        return 0.115
    return GROUND


def lerp(a, b, t):
    return a + (b - a) * t


class Track:
    """Rounded centerline through the route, with smooth lane changes at junctions."""

    def __init__(self, route):
        self.chunks = []
        self.starts = [0.0]
        self.bends = []
        lengths = [math.hypot(b.x - a.x, b.y - a.y) for a, b in zip(route, route[1:])]
        headings = [math.atan2(b.y - a.y, b.x - a.x) for a, b in zip(route, route[1:])]
        corners = [None]
        for i, node in enumerate(route[1:-1], 1):
            turn = (headings[i] - headings[i - 1] + math.pi) % math.tau - math.pi
            if abs(turn) < 0.025 or node.kind != "road":
                corners.append(None)
                continue
            trim = min(4.0, lengths[i - 1] * 0.44, lengths[i] * 0.44)
            x, y = node.x, node.y
            before, after = headings[i - 1], headings[i]
            start = (x - math.cos(before) * trim, y - math.sin(before) * trim)
            end = (x + math.cos(after) * trim, y + math.sin(after) * trim)
            points = []
            for j in range(13):
                t = j / 12
                u = 1 - t
                px = u * u * start[0] + 2 * t * u * x + t * t * end[0]
                py = u * u * start[1] + 2 * t * u * y + t * t * end[1]
                angle = math.atan2(u * math.sin(before) + t * math.sin(after),
                                   u * math.cos(before) + t * math.cos(after))
                # Curvature of the quadratic Bézier. Used to brake before a bend.
                d_x = 2 * trim * (u * math.cos(before) + t * math.cos(after))
                d_y = 2 * trim * (u * math.sin(before) + t * math.sin(after))
                radius = math.hypot(d_x, d_y) ** 3 / (4 * trim * trim * abs(math.sin(turn)) + 1e-8)
                points.append((px, py, angle, max(0.35, radius)))
            corners.append(points)
        corners.append(None)
        for i, (a, b) in enumerate(zip(route, route[1:])):
            beginning, ending = corners[i:i + 2]
            points = (beginning[6:] if beginning else [(a.x, a.y, headings[i], math.inf)])
            points += ending[:7] if ending else [(b.x, b.y, headings[i], math.inf)]
            distances = [0.0]
            for p, q in zip(points, points[1:]):
                distances.append(distances[-1] + math.dist(p[:2], q[:2]))
            start_height = deck_height(route[i - 1], a, 1) if i else deck_height(a, b, 0)
            end_height = deck_height(b, route[i + 2], 0) if i + 2 < len(route) else deck_height(a, b, 1)
            width = a.lanes[b]
            blend_in = bool(beginning) or (i > 0 and route[i - 1].lanes[a] != width)
            blend_out = bool(ending) or (i + 2 < len(route) and b.lanes[route[i + 2]] != width)
            if a.decks[b] == "ring":
                blend_in = blend_out = False
            self.chunks.append((points, distances, a, b, start_height, end_height,
                                width / 2, blend_in, blend_out))
            self.bends.extend((self.starts[-1] + d, p[3])
                              for d, p in zip(distances, points) if math.isfinite(p[3]))
            self.starts.append(self.starts[-1] + distances[-1])
        self.bend_positions = [d for d, _ in self.bends]

    def length(self, edge):
        return self.chunks[edge][1][-1]

    def pose(self, edge, distance, lateral):
        points, distances, a, b, start_h, end_h, width, blend_in, blend_out = self.chunks[edge]
        distance = min(max(0, distance), distances[-1])
        i = min(bisect_right(distances, distance) - 1, len(points) - 2)
        p, q = points[i:i + 2]
        t = (distance - distances[i]) / (distances[i + 1] - distances[i])
        angle = p[2] + ((q[2] - p[2] + math.pi) % math.tau - math.pi) * t
        x, y = lerp(p[0], q[0], t), lerp(p[1], q[1], t)
        # Taper the lateral offset at tight junctions, where the next
        # carriageway has a different centerline or shares one narrow strip.
        taper = 5.5
        u = min(1, distance / taper if blend_in else 1,
                (distances[-1] - distance) / taper if blend_out else 1)
        offset = width * lateral * u * u * (3 - 2 * u)
        x -= math.sin(angle) * offset
        y += math.cos(angle) * offset
        z = deck_height(a, b, distance / distances[-1])
        pitch = 0.0
        if upper_deck(a, b):
            z = bridge_height(y)
            pitch = math.atan2(bridge_height(y + 0.25) - bridge_height(y - 0.25), 0.5)
        elif a.decks[b] != "ring":
            incoming = max(0, 1 - distance / 4)
            outgoing = max(0, 1 - (distances[-1] - distance) / 4)
            z = lerp(z, (start_h + z) / 2, incoming)
            z = lerp(z, (end_h + z) / 2, outgoing)
        return x, y, z, angle, pitch

    def turn_speed(self, edge, distance, cruise, turn_rate, braking):
        position = self.starts[edge] + distance
        lookahead = cruise * cruise / (2 * braking) + 2
        begin = bisect_right(self.bend_positions, position - 0.55)
        end = bisect_right(self.bend_positions, position + lookahead)
        squared = cruise * cruise
        for location, radius in self.bends[begin:end]:
            speed = min(turn_rate * radius * 0.78, math.sqrt(2.2 * radius))
            squared = min(squared, speed * speed + 2 * braking * max(0, location - position - 0.6))
        return math.sqrt(squared)

