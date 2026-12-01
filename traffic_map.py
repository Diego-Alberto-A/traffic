"""Road centerlines for streets_layout_corrected.glb, in diagram coordinates."""

import math

CARRIAGEWAYS = [
 [(104,197),(1103,197)],
 [(1103,197),(1103,1205)],
 [(1103,1205),(104,1205)],
 [(104,1205),(104,197)],
 # north inner lanes and the corner loops
 [(1080,215),(964,215),(964,275),(980,294),(1080,294),(1080,215)],
 [(128,215),(128,294),(270,294),(270,215),(128,215)],
 [(128,215),(128,312)], [(1080,294),(1080,312)],
 [(945,215),(770,215),(770,467)],
 [(750,467),(750,215),(514,215),(514,467)],
 [(492,467),(492,215),(292,215),(292,340),(360,340)],
 # Top side blocks and west/east access
 [(270,340),(270,312),(128,312),(128,467),(270,467)],
 [(292,355),(292,467),(492,467)],
 [(945,355),(945,467),(770,467)],
 [(492,467),(750,467),(945,467)],
 [(1080,467),(968,467),(968,312),(1080,312),(1080,467)],
 # Upper central and side districts
 [(282,486),(128,486),(128,720),(282,720),(282,486)],
 [(492,486),(303,486)],
 [(303,626),(303,720),(492,720),(492,486)],
 [(303,486),(303,609),(360,609)],
 [(514,486),(605,486)],
 [(750,486),(665,486)],
 [(514,486),(514,720),(750,720),(750,486)],
 [(770,486),(923,486),(923,609),(900,609)],
 [(900,626),(923,626),(923,720),(770,720),(770,486)],
 [(1080,486),(945,486),(945,720),(1080,720),(1080,486)],
 # Middle cross street, roundabout below left
 [(330,743),(128,743)], [(330,743),(330,859)],
 [(350,859),(350,743)], [(492,743),(350,743)],
 [(770,937),(923,937),(923,743),(750,743),(514,743)],
 [(1080,743),(945,743),(945,937),(1080,937),(1080,743)],
 [(492,937),(492,743)], [(514,743),(514,937)],
 [(750,937),(750,743)], [(770,743),(770,937)],
 [(128,743),(128,937),(252,937)],
 [(432,937),(492,937),(605,937)],
 [(492,960),(432,960)],
 [(665,937),(750,937),(923,937)],
 # Lower roads, with a split around the roundabout.
 [(252,960),(128,960),(128,1178),(330,1178),(330,1084),(255,1084)],
 [(255,1068),(330,1068),(330,1040)],
 [(350,1040),(350,1178),(492,1178),(492,960)],
 [(514,960),(514,1178),(750,1178),(750,960)],
 [(770,960),(770,1178),(913,1178),(913,1084),(878,1084)],
 [(878,1068),(913,1068),(913,960),(770,960)],
 [(1080,960),(945,960),(945,1178),(1080,1178),(1080,960)],
 # Map edge links
 [(104,467),(128,467)],[(1080,467),(1103,467)],
 [(104,720),(128,720)],[(1080,720),(1103,720)],
 [(104,937),(128,937)],[(1080,937),(1103,937)],
 [(104,1178),(128,1178)],[(1080,1178),(1103,1178)],
]

# Continue the three centerlines whose painted lanes were added in the final export.
CARRIAGEWAYS += [
    [(270, 467), (270, 340)], [(945, 215), (945, 355)],
    [(750, 960), (514, 960)], [(1080, 215), (128, 215)],
    [(128, 1178), (1080, 1178)], [(1080, 1178), (1103, 1178)],
]

# Same transform the map exporter used. Simulation x/y becomes engine x/z.
DIAGRAM_SCALE = 0.45
DIAGRAM_ORIGIN = (604, 700)
LANE_WIDTH = 3.8
ROUNDABOUT = (342, 948)
RING_RADIUS = 95 - LANE_WIDTH / DIAGRAM_SCALE
SIGNALS = (
    ("F", (503, 476.5), (480, 450), 0),
    ("G", (760, 476.5), (783, 450), 6),
    ("N", (503, 948.5), (480, 925), 12),
    ("O", (760, 948.5), (783, 925), 18),
)


def world(point):
    return tuple((value - origin) * DIAGRAM_SCALE
                 for value, origin in zip(point, DIAGRAM_ORIGIN))


def bridge_height(z):
    y = z / DIAGRAM_SCALE + DIAGRAM_ORIGIN[1]

    def smooth(t):
        t = max(0, min(1, t))
        return t * t * (3 - 2 * t)

    return 0.16 + 4.8 * min(smooth((y - 530) / 135), smooth((891 - y) / 96))


def build(node_type):
    """Splice the notebook's goals and signal agents into the exported lanes."""
    nodes, outgoing, connectors = {}, {}, set()

    def node(point, name=None, kind="road"):
        if point not in nodes:
            nodes[point] = node_type(name or f"{point[0]:g},{point[1]:g}", *world(point),
                                     10, kind, LANE_WIDTH)
        return nodes[point]

    def link(a, b, *, connector=False, yield_to=False, width=LANE_WIDTH, deck="road"):
        start, end = node(a), node(b)
        if end in start.next_nodes or start is end:
            return
        start.next_nodes.append(end)
        start.lanes[end] = width
        start.decks[end] = deck
        if yield_to:
            start.intersections.append(end)
        if connector:
            connectors.add((start, end))

    def chain(points, **options):
        for a, b in zip(points, points[1:]):
            link(a, b, **options)

    portals = (
        ((94, 215), (104, 215), "1S"), ((1113, 215), (1103, 215), "2S"),
        ((94, 1188), (104, 1188), "3S"), ((1113, 1188), (1103, 1188), "4S"),
    )
    # Each destination's waypoint sits in its open aisle. Routes enter and exit
    # through the two authored access spurs, without driving through a building.
    lots = (
        [(292, 340), (365, 340), (378, 344), (380, 348), (374, 355), (292, 355)],
        [(945, 355), (891, 355), (877, 353), (873, 348), (879, 340), (945, 340)],
        [(303, 609), (368, 609), (378, 613), (380, 618), (374, 626), (303, 626)],
        [(923, 609), (887, 609), (876, 613), (873, 618), (879, 626), (923, 626)],
        [(330, 1084), (247, 1084), (233, 1080), (228, 1076), (234, 1068), (330, 1068)],
        [(913, 1084), (869, 1084), (855, 1080), (852, 1076), (860, 1068), (913, 1068)],
    )
    spawns = [node(point, label, "spawn") for point, _, label in portals]
    parkings = [node(points[3], f"{i}P", "parking") for i, points in enumerate(lots, 1)]
    middle = [
        (503, 206), (760, 206), (281, 206), (954, 206), (116, 206), (1091.5, 206),
        (116, 476.5), (286.5, 476.5), (503, 476.5), (760, 476.5), (935, 476.5), (1091.5, 476.5),
        (116, 731.5), (292.5, 731.5), (340, 731.5), (503, 731.5), (760, 731.5),
        (934, 731.5), (1091.5, 731.5),
        (116, 948.5), (503, 948.5), (760, 948.5), (934, 948.5), (1091.5, 948.5),
        (116, 1191.5), (340, 1191.5), (503, 1191.5), (760, 1191.5), (929, 1191.5),
        (1091.5, 1191.5),
    ]
    anchors = {p for road in [*CARRIAGEWAYS, *lots] for p in road}
    anchors.update(point for _, point, _ in portals)
    # Split the longer asphalt strips exactly where their perpendicular
    # carriageways end so a route can join them there.
    for road in CARRIAGEWAYS:
        for a, b in zip(road, road[1:]):
            dx, dy = b[0] - a[0], b[1] - a[1]
            length_sq = dx * dx + dy * dy
            splits = sorted(((p[0] - a[0]) * dx + (p[1] - a[1]) * dy, p)
                            for p in anchors
                            if (p[0] - a[0]) * dy == (p[1] - a[1]) * dx
                            and min(a[0], b[0]) <= p[0] <= max(a[0], b[0])
                            and min(a[1], b[1]) <= p[1] <= max(a[1], b[1]))
            assert splits[0] == (0, a) and splits[-1] == (length_sq, b)
            chain([p for _, p in splits])

    # These short links cross the gaps in the divided roads at junctions.
    # Group actual approach headings to omit U-turns and preserve the median.
    def unit(a, b):
        distance = math.dist(a, b)
        return tuple((q - p) / distance for p, q in zip(a, b))

    def dot(a, b):
        return sum(p * q for p, q in zip(a, b))

    incoming = {p: [] for p in nodes}
    coordinates = {n: p for p, n in nodes.items()}
    for p, n in nodes.items():
        outgoing[p] = [coordinates[b] for b in n.next_nodes]
        for q in outgoing[p]:
            incoming[q].append(p)

    controls = {}
    for cx, cy in middle:
        corners = [p for p in nodes if abs(p[0] - cx) <= 14 and abs(p[1] - cy) <= 14]
        phases = {}
        for a in corners:
            arrivals = [p for p in incoming[a] if p not in corners]
            if not arrivals:
                continue
            for p in arrivals:
                u = unit(p, a)
                direction = (int(math.copysign(1, -u[0])), 0) if abs(u[0]) > abs(u[1]) else (
                    0, int(math.copysign(1, -u[1])))
                phases.setdefault(direction, []).append((node(p), node(a)))
            for b in corners:
                if a == b or b in outgoing[a]:
                    continue
                departures = [q for q in outgoing[b] if q not in corners]
                change = unit(a, b)
                if any(dot(unit(p, a), unit(b, q)) >= -0.1 and
                       dot(unit(p, a), change) >= -0.01 and dot(unit(b, q), change) >= -0.01
                       for p in arrivals for q in departures):
                    link(a, b, connector=True, width=0)
        controls[cx, cy] = phases

    # Connect one-way approaches to the deck. The middle road passes underneath.
    chain([(605, 486), (624, 492), (635, 530)], width=0, deck="ramp")
    chain([(665, 486), (646, 492), (635, 530)], width=0, deck="ramp")
    chain([(635, 530), (635, 891)], deck="bridge")
    chain([(635, 891), (646, 931), (665, 937)], width=0, deck="ramp")
    chain([(635, 891), (624, 931), (605, 937), (605, 960), (514, 960)],
          width=0, deck="ramp")

    ring_count = 48
    ring = [(ROUNDABOUT[0] + RING_RADIUS * math.cos(math.tau * i / ring_count),
             ROUNDABOUT[1] - RING_RADIUS * math.sin(math.tau * i / ring_count))
            for i in range(ring_count)]
    for i, p in enumerate(ring):
        node(p, {0: "RE", 12: "RN", 24: "RW", 36: "RS"}.get(i, f"Ring {i}")).speed = 6
    chain([*ring, ring[0]], deck="ring")
    for p in [(330, 859), (252, 937), (432, 960), (330, 1040)]:
        entry = min(ring, key=lambda q: math.dist(p, q))
        link(p, entry, connector=True, yield_to=True, width=0)
        node(p).speed = 6
    for q in [(350, 859), (252, 960), (432, 937), (350, 1040)]:
        exit = min(ring, key=lambda p: math.dist(p, q))
        link(exit, q, connector=True, width=0)
        node(q).speed = 6

    for start, road, _ in portals:
        chain([start, road, start], connector=True, width=0)
        node(start).speed = 6
    for points in lots:
        chain(points, width=0, deck="parking")
        for p in points[1:-1]:
            node(p).speed = 6

    link((964, 215), (945, 215), connector=True, width=0)
    link((945, 467), (945, 355), width=0)

    signals = [(label, pole, phase, controls[center]) for label, center, pole, phase in SIGNALS]
    return list(nodes.values()), spawns, parkings, signals, connectors
