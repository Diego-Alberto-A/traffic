"""Traffic agents from agentes_metas_regret_stress_bidirectional.ipynb."""

import heapq
import math
import random
from dataclasses import dataclass, field
from functools import cache
from itertools import count, permutations, product
from types import SimpleNamespace

import traffic_map
from traffic_motion import Track, upper_deck


@dataclass(eq=False)        # eq=False: dos nodos son iguales sólo si son el mismo objeto
class Node:
    """Un punto del mapa. Las calles son flechas de un nodo a otro."""
    name: str                   # nombre que se dibuja
    x: float                    # posición (m)
    y: float                    # posición (m); crece hacia abajo, como en la pantalla
    speed: float                # velocidad preferida para llegar a este nodo (m/s)
    kind: str = "road"          # "road" (calle), "spawn" (entrada / salida) o "parking"
    lane_width: float = 8       # ancho de un carril (m)
    next_nodes: list = field(default_factory=list)      # a qué nodos se puede ir desde aquí
    intersections: list = field(default_factory=list)   # a cuáles de esos se entra cediendo el paso
    lanes: dict = field(default_factory=dict)  # ancho para este sentido, por conexión
    decks: dict = field(default_factory=dict)


NODES, SPAWNS, PARKINGS, LIGHTS, CONNECTORS = traffic_map.build(Node)


@cache
def road_length(a, b):
    """Largo de la calle a -> b: la distancia en línea recta entre los dos nodos (m)."""
    return math.dist((a.x, a.y), (b.x, b.y))


def side_of(a, b, x, y):
    """Qué tan a la derecha de la línea a -> b está el punto (x, y), en metros
    (negativo: está a la izquierda).

    Es el producto cruz entre el vector de la calle (b − a) y el vector hacia el
    punto (p − a), dividido entre el largo de la calle."""
    return ((b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x)) / road_length(a, b)

def route_length(route):
    """Largo total de una ruta (lista de nodos): la suma del largo de cada calle."""
    return sum(road_length(a, b) for a, b in zip(route, route[1:]))


def shortest_route(start, goal, excluded, blocked):
    """Dijkstra para un tramo, sin entrar a otras terminales o estacionamientos."""
    order = count()
    queue = [(0, next(order), start)]
    distances, previous = {start: 0}, {}
    while queue:
        distance, _, node = heapq.heappop(queue)
        if distance != distances[node]:
            continue
        if node is goal:
            route = [node]
            while route[-1] is not start:
                route.append(previous[route[-1]])
            return tuple(reversed(route))
        for neighbor in node.next_nodes:
            if (neighbor in excluded or (node, neighbor) in blocked or
                    (neighbor.kind != "road" and neighbor is not goal)):
                continue
            candidate = distance + road_length(node, neighbor)
            if candidate < distances.get(neighbor, math.inf):
                distances[neighbor], previous[neighbor] = candidate, node
                heapq.heappush(queue, (candidate, next(order), neighbor))
    return ()


@cache
def shortest_routes(start, goal, limit):
    """Los primeros caminos simples de Yen, sin enumerar todos los desvíos."""
    first = shortest_route(start, goal, set(), set())
    if not first:
        return ()
    routes, queue, known = [first], [], {first}
    order = count()
    while len(routes) < limit:
        last = routes[-1]
        for i, spur in enumerate(last[:-1]):
            prefix = last[:i + 1]
            blocked = {(route[i], route[i + 1]) for route in routes
                       if len(route) > i + 1 and route[:i + 1] == prefix}
            tail = shortest_route(spur, goal, set(prefix[:-1]), blocked)
            route = prefix[:-1] + tail
            if tail and route not in known:
                known.add(route)
                heapq.heappush(queue, (route_length(route), next(order), route))
        if not queue:
            break
        routes.append(heapq.heappop(queue)[2])
    return routes


def trip_plans(start, exit, stops, factor=1.5, limit=4):
    """Conserva las opciones más cortas dentro del límite del notebook."""
    plans = []
    for places in permutations(PARKINGS, stops):
        legs = zip((start, *places), (*places, exit))
        for parts in product(*(shortest_routes(a, b, limit) for a, b in legs)):
            plans.append([start] + [n for part in parts for n in part[1:]])
    if not plans:
        raise ValueError(f"No route from {start.name} to {exit.name} via {stops} destinations")
    shortest = heapq.nsmallest(limit, plans, key=route_length)
    return [plan for plan in shortest if route_length(plan) <= factor * route_length(shortest[0])]


class Regret:
    """Aprende qué plan conviene a partir del arrepentimiento (regret).

    regret[i] = segundos que se habrían ahorrado con el plan i, comparado con lo que se
    usó. Positivo: ese plan era mejor. Negativo: era peor.
    Un objeto Regret lo comparten todos los carros que hacen el mismo tipo de viaje."""

    def __init__(self, options, rng, explore, forget):
        """options: lista de planes. rng: generador de azar del modelo.
        explore: probabilidad de probar un plan al azar.
        forget: cuánto se conserva de lo aprendido antes (0.8 = 80 %)."""
        self.options, self.rng = options, rng
        self.explore, self.forget = explore, forget
        self.regret = [0.0] * len(options)

    def choose(self, times):
        """Regresa el índice del plan elegido.
        times[i]: tiempo estimado del plan i con el tráfico de ahora (s).

        Puntuación de cada plan = tiempo estimado − arrepentimiento. Si en viajes
        pasados un plan habría ahorrado 20 s, ahora "parece" 20 s más rápido; si habría
        costado 20 s más, parece 20 s más lento. Gana la menor puntuación. Así, si los
        carros anteriores tomaron un plan malo, los siguientes se cambian a otro."""
        if self.rng.random() < self.explore:
            # a veces prueba uno al azar, para descubrir planes que nadie ha usado
            return self.rng.randrange(len(self.options))
        scores = [time - regret for time, regret in zip(times, self.regret)]
        return scores.index(min(scores))

    def learn(self, chosen, real_time, times):
        """chosen: índice del plan que se usó. real_time: lo que tardó de verdad (s).
        times: lo que habría tardado con cada plan, según las velocidades de ahora.

        Para cada otro plan, lo que se habría ahorrado es real_time − times[i];
        para el que se usó es 0. Lo viejo se multiplica por `forget` para que pese
        más lo reciente:  R_i = forget · R_i + ahorro_i"""
        for i, time in enumerate(times):
            saved = 0 if i == chosen else real_time - time
            self.regret[i] = self.forget * self.regret[i] + saved

class Stoplight:
    """Las calles que llegan a su nodo toman turnos: verde, luego todo en rojo, luego
    la siguiente calle. El color depende sólo del reloj."""

    def __init__(self, parameters, approaches, offset):
        self.p = parameters
        self.approaches = list(approaches.values())
        self.timer = offset

    def step(self):
        self.timer += self.p.dt     # lo único que hace: avanzar su reloj

    def green_phase(self):
        """Cada turno dura green_time + all_red_time segundos (verde y luego todo rojo,
        para que el último carro termine de cruzar). El ciclo completo es
        turno × número de calles. timer % ciclo dice en qué parte del ciclo va, y
        divmod(…, turno) da de quién es el turno (index) y cuánto lleva (elapsed)."""
        turn = self.p.green_time + self.p.all_red_time
        index, elapsed = divmod(self.timer % (turn * len(self.approaches)), turn)
        return int(index) if elapsed < self.p.green_time else None

# estados de la máquina de estados
ESPERANDO = "ESPERANDO"         # todavía no aparece
MANEJANDO = "MANEJANDO"         # sigue su plan
ALTO = "ALTO"                   # frena o espera por un semáforo en rojo
CEDIENDO = "CEDIENDO"           # detenido antes de un cruce, esperando un hueco
ESTACIONADO = "ESTACIONADO"     # está en una de sus paradas
TERMINADO = "TERMINADO"         # llegó a la salida y desapareció
ON_MAP = (MANEJANDO, ALTO, CEDIENDO, ESTACIONADO)   # estados en los que se ve en el mapa


def approach(value, goal, step):
    """Mueve `value` hacia `goal`, pero nunca más de `step`.
    Sirve para que la rapidez y el ángulo cambien poco a poco, no de golpe."""
    return value + max(-step, min(step, goal - value))


class Car:
    """Carro con metas: aparece en su entrada, pasa por sus estacionamientos
    y desaparece en su salida."""

    def __init__(self, model, color, stops):
        """color: color para dibujarlo. stops: cuántos estacionamientos visita (1 o 2)."""
        self.model, self.p = model, model.p
        rng = model.random
        self.color, self.stops = color, stops

        # ---------- metas ----------
        self.home = rng.choice(SPAWNS)                                  # dónde aparece
        self.exit = rng.choice([s for s in SPAWNS if s is not self.home])   # dónde desaparece
        self.learner = self.model.learner(self.home, self.exit, stops)  # compartido por tipo de viaje
        self.plan, self.goals = None, []        # se eligen al aparecer

        # ---------- VARIABLES DE CONTROL ----------
        self.x, self.y = self.home.x, self.home.y   # posición (m)
        self.angle = 0.0                    # rumbo (rad): 0 = derecha, crece hacia abajo
        self.speed = 0.0                    # rapidez actual (m/s)
        self.accel = 0.0                    # aceleración actual (m/s²); negativa = frenando
        self.cruise_speed = 0.0             # velocidad deseada sin tráfico (m/s), ver pick_speed
        self.dt = self.p.dt                 # diferencial de tiempo (s por paso)
        self.d_angle = 0.0                  # diferencial de rotación en este paso (rad)
        self.height, self.pitch = 0.0, 0.0
        self.lateral = 1.0
        self.yield_cleared = -1
        self.turn_rate = math.radians(90)   # rotación máxima (rad/s)
        self.max_accel = 2.0                # cambio máximo de rapidez, al acelerar y al frenar (m/s²)

        # ---------- forma de manejar ----------
        # preferencia de velocidad: el carro quiere ir al n % de la velocidad de cada nodo,
        # con n al azar entre 70 % y 120 %
        self.preference = rng.uniform(self.p.min_preference, self.p.max_preference)
        self.variation = 0.05       # cada calle elige entre n − 5 % y n + 5 %
        self.node_speed = None      # velocidad del nodo con la que se calculó cruise_speed
        self.lane = "right"
        self.stop_gap = 12          # se detiene a esta distancia del nodo, en rojo o al ceder (m)
        self.entry_distance = 15    # lugar que quiere ocupar después de un cruce (m)
        self.clear_radius = 12      # espacio libre que pide alrededor de ese lugar (m)
        self.spare_time = 1         # margen al calcular si le da tiempo de cruzar (s)
        self.group_radius = 30      # carros más cerca que esto en su calle forman un grupo (m)
        self.traffic_distance = 25  # con alguien más cerca que esto, va a su ritmo (m)
        self.crowd_distance = 50    # carros adelante a menos de esto cuentan como tráfico (m)
        self.crowd_slowdown = 0.1   # cada carro de tráfico baja 10 % la velocidad deseada
        self.car_length = 4.5       # largo del carro (m)
        # Art. 38, fr. IX: "Conservar, respecto del vehículo que le precede, una distancia de
        # seguridad de al menos cinco metros en movimiento y de un metro cuando se encuentre
        # detenido, aumentándola cuando las condiciones lo requieran."
        self.gap_moving, self.gap_stopped = 5, 1    # (m)
        self.reaction_time = 1      # s: a más rapidez, más distancia; también es cuánto predice

        # ---------- estado ----------
        self.state = ESPERANDO
        self.timer = rng.uniform(0, self.p.max_start_delay)  # segundos para aparecer
        self.current = self.target = self.following = None  # nodo pasado, al que va, el que sigue

    # ---------- metas ----------
    def start_trip(self):
        """Aparece en su entrada: elige su plan y se pone al inicio de la primera calle."""
        # preferencia de cada plan: su tiempo estimado con el tráfico de ahora
        times = [self.model.route_time(plan) for plan in self.learner.options]
        self.choice = self.learner.choose(times)
        self.plan = self.learner.options[self.choice]
        # metas en orden: los estacionamientos del plan y al final la salida
        self.goals = [n for n in self.plan if n.kind == "parking"] + [self.exit]
        self.route = self.plan[1:]          # nodos que le faltan
        self.current, self.target, self.following = self.home, self.route.pop(0), self.route.pop(0)
        self.track = Track(self.plan)
        self.edge, self.progress = 0, 0.0
        self.x, self.y, self.height, self.angle, self.pitch = self.track.pose(0, 0, self.lateral)
        self.speed = self.accel = self.trip_time = self.road_time = 0
        self.pick_speed()
        self.state = MANEJANDO

    def reach_goal(self):
        """Cumplió una meta. Si era un estacionamiento, se para un rato.
        Si era la salida, aprende de su viaje y desaparece."""
        self.goals.pop(0)
        if self.goals:
            self.state, self.timer = ESTACIONADO, self.p.parking_time
            return
        self.model.save_speed(self.current, self.target, self.road_time)
        # compara lo que tardó con lo que habría tardado con cada plan
        times = [self.model.route_time(plan) for plan in self.learner.options]
        self.learner.learn(self.choice, self.trip_time, times)
        self.state = TERMINADO

    def next_road(self):
        """Pasa a la siguiente calle del plan y guarda qué tan rápido hizo la anterior."""
        self.model.save_speed(self.current, self.target, self.road_time)
        self.current, self.target = self.target, self.following
        self.following = self.route.pop(0) if self.route else None
        self.edge += 1
        self.progress = 0.0
        self.road_time = 0
        self.pick_speed()

    def pick_speed(self):
        """Velocidad deseada (cruise_speed) para la calle a la que entra.

        Sólo se recalcula cuando cambia la velocidad preferida del nodo al que va.
        Con preferencia n, se elige al azar entre (n − 5 %) y (n + 5 %) de esa velocidad.
        Ejemplo: n = 90 % y el nodo pide 10 m/s → entre 8.5 y 9.5 m/s."""
        if self.target.speed != self.node_speed:
            self.node_speed = self.target.speed
            self.cruise_speed = self.node_speed * self.model.random.uniform(
                self.preference - self.variation, self.preference + self.variation)

    def along(self):
        """Metros recorridos sobre la calle actual."""
        return self.progress

    def predict(self, seconds, step=0.1):
        """Posiciones futuras del carro cada `step` segundos durante `seconds`.

        Supone que mantiene su aceleración y su velocidad de giro (d_angle / dt).
        En cada pedacito: v = v + a·step (sin bajar de 0 ni pasar de su velocidad deseada),
        ángulo = ángulo + giro·step, y avanza v·step en esa dirección.
        Así se nota si un carro está frenando fuerte o acelerando rápido."""
        x, y, angle, speed = self.x, self.y, self.angle, self.speed
        turn = self.d_angle / self.dt
        top = max(self.speed, self.cruise_speed)
        points = [(x, y)]
        for _ in range(int(seconds / step)):
            speed = max(0, min(top, speed + self.accel * step))
            angle += turn * step
            x, y = x + math.cos(angle) * speed * step, y + math.sin(angle) * speed * step
            points.append((x, y))
        return points

    # ---------- percepción ----------
    def look_around(self):
        """Elige carril según su grupo, cuenta el tráfico y busca al carro de adelante.

        Regresa (gap, leader, yielding, crowd):
        gap: distancia al carro de adelante (m), o infinito si no hay.
        leader: ese carro (o None).
        yielding: True si debe orillarse y bajar la velocidad para que lo rebasen.
        crowd: cuántos carros hay adelante en su calle, a menos de crowd_distance."""
        others = [a for a in self.model.cars if a is not self and a.state in ON_MAP
                  and upper_deck(a.current, a.target) == upper_deck(self.current, self.target)]
        road = (self.current, self.target)
        mine = self.along()
        same_road = [a for a in others if (a.current, a.target) == road]
        group = [a for a in same_road if math.dist((a.x, a.y), (self.x, self.y)) < self.group_radius]
        if self.target.kind != "road" or not self.current.lanes[self.target]:
            group = []      # entrando a un estacionamiento o a la salida no se rebasa
        crowd = sum(0 < a.along() - mine < self.crowd_distance for a in same_road)

        # Art. 38, fr. VII: "Rebasar otro vehículo sólo por el lado izquierdo."
        # Art. 38, fr. VIII: "Alinearse a la derecha y reducir la velocidad cuando otro
        # vehículo intente adelantarlo."
        # En un grupo se saca el promedio de la velocidad deseada (incluyéndose).
        # Los más lentos que el promedio van a la derecha y ceden; los demás van a la
        # izquierda para rebasar. Sin grupo, circula por la derecha.
        mean = sum(a.cruise_speed for a in group + [self]) / (len(group) + 1)
        yielding = bool(group) and self.cruise_speed < mean
        self.lane = "left" if group and not yielding else "right"

        # carro de adelante: el más cercano de estos dos casos
        gap, leader = math.inf, None
        my_side = side_of(*road, self.x, self.y)
        for a in others:
            if (a.current, a.target) == road:
                # 1) en su misma calle, más adelante y en su mismo carril; el carril se mide
                #    con la posición real, porque cambiar tarda un poco
                ahead = a.along() - mine
                same_lane = abs(side_of(*road, a.x, a.y) - my_side) < traffic_map.LANE_WIDTH * 0.65
                if ahead <= 0 or not same_lane:
                    continue
            elif a.current is self.target and a.target is not self.current:
                # 2) ya pasó el nodo al que va, aunque tome otra calle: distancia en línea
                #    recta (no cuenta a los que vienen de frente en doble sentido)
                ahead = self.track.length(self.edge) - mine + a.along()
            else:
                continue
            if ahead < gap:
                gap, leader = ahead, a
        return gap, leader, yielding, crowd

    def spot_is_free(self):
        """¿Puede entrar al cruce? El "lugar" es un punto entry_distance metros dentro de
        la calle a la que quiere entrar.

        Tiempo para llegar ahí desde parado: de d = ½·a·t² sale t = √(2d / a), más
        spare_time. Durante ese tiempo predice a cada carro con `predict` (posición,
        rapidez, aceleración y giro). Si alguno va a quedar a menos de clear_radius del
        lugar, no está libre."""
        length = self.track.length(self.edge + 1)
        spot = self.track.pose(self.edge + 1, min(self.entry_distance, length), self.lateral)[:2]
        seconds = math.sqrt(2 * math.dist((self.x, self.y), spot) / self.max_accel) + self.spare_time
        return not any(math.dist(point, spot) < self.clear_radius
                       for a in self.model.cars if a is not self and a.state in ON_MAP
                       for point in a.predict(seconds))

    # ---------- un paso de la máquina de estados ----------
    def step(self):
        a = self.max_accel
        self.d_angle = 0
        if self.state == TERMINADO:
            return

        # 1) esperando para aparecer o estacionado: sólo cuenta el tiempo
        if self.state in (ESPERANDO, ESTACIONADO):
            self.timer -= self.dt
            if self.timer > 0:
                return
            if self.state == ESTACIONADO:
                self.next_road()            # sigue con su plan
                self.state = MANEJANDO
            elif all(math.dist((c.x, c.y), (self.home.x, self.home.y)) > 2 * self.clear_radius
                     for c in self.model.cars if c.state in ON_MAP):
                self.start_trip()           # aparece sólo si su entrada está libre
            return

        self.trip_time += self.dt           # tiempo manejando (sin contar lo estacionado)
        self.road_time += self.dt           # tiempo en la calle actual

        # 2) cediendo el paso: entra cuando su lugar está libre
        if self.state == CEDIENDO:
            if not self.spot_is_free():
                self.accel = 0
                return
            self.state = MANEJANDO
            self.yield_cleared = self.edge

        left = self.track.length(self.edge) - self.along()
        stop_gap = min(self.stop_gap, self.track.length(self.edge) * 0.55)
        gap, leader, yielding, crowd = self.look_around()

        # 3) semáforo. Distancia para frenar de v a 0: d = v² / 2a. Pasa a ALTO sólo si
        #    todavía alcanza a frenar antes de la línea; si ya está encima, sigue
        #    (como un amarillo) y el todo rojo le da tiempo de cruzar.
        control = self.model.controls.get((self.current, self.target))
        if control and control[0].green_phase() != control[1]:
            if self.state == MANEJANDO and left - stop_gap >= self.speed ** 2 / (2 * a) - 1:
                self.state = ALTO
        elif self.state == ALTO:
            self.state = MANEJANDO

        # 4) rapidez deseada: empieza en su velocidad deseada y se va limitando
        wanted = self.cruise_speed
        # tráfico: cada carro adelante en su calle baja 10 % lo que quiere ir (hasta la mitad)
        wanted *= max(0.5, 1 - self.crowd_slowdown * crowd)
        if yielding:                        # fr. VIII: reduce la velocidad para que lo rebasen
            wanted *= 0.9
        if leader:
            # predice dónde estará el de adelante en reaction_time segundos (con su
            # aceleración). Si frena fuerte, el hueco futuro es más chico que el de
            # ahora y empieza a frenar desde ya:
            # hueco futuro = distancia a su posición futura − lo que yo avanzo en ese tiempo
            T = self.reaction_time
            future_gap = math.dist((self.x, self.y), leader.predict(T)[-1]) - self.speed * T
            gap = min(gap, future_gap)
            if gap < self.traffic_distance:
                # va al ritmo que tendrá el de adelante: v + a·T (si frena, más lento)
                wanted = min(wanted, max(0, leader.speed + leader.accel * T))
        # fr. IX: espacio que necesita = su largo + 1 m parado, o en movimiento lo mayor
        # entre 5 m y rapidez × tiempo de reacción
        space = self.car_length + (self.gap_stopped if self.speed < 0.5
                                   else max(self.gap_moving, self.speed * self.reaction_time))
        # fórmula de frenado: para frenar en d metros, la rapidez máxima es v = √(2·a·d)
        wanted = min(wanted, math.sqrt(2 * a * max(0, gap - space)))
        # la misma fórmula para detenerse en su meta, antes de un cruce o en un rojo
        at_goal = self.target is self.goals[0]
        crossing = (self.following in self.target.intersections and
                    self.yield_cleared != self.edge)
        if at_goal or crossing or self.state == ALTO:
            room = left - (0 if at_goal else stop_gap)
            wanted = min(wanted, math.sqrt(2 * a * max(0, room)))
        wanted = min(wanted, self.track.turn_speed(
            self.edge, self.progress, self.cruise_speed, self.turn_rate, a))
        old_speed = self.speed
        self.speed = approach(self.speed, wanted, a * self.dt)  # cambia como mucho a·dt
        self.accel = (self.speed - old_speed) / self.dt          # aceleración de este paso

        # Integra rapidez·dt sobre el carril. La rotación conserva el
        # diferencial del notebook y sigue la tangente del camino.
        distance = self.speed * self.dt
        self.progress += distance
        old_lateral = self.lateral
        self.lateral = approach(self.lateral, 1 if self.lane == "right" else -1,
                                min(1.2 * self.dt, distance * 0.25))
        if not (at_goal or crossing or self.state == ALTO):
            while self.progress >= self.track.length(self.edge):
                remainder = self.progress - self.track.length(self.edge)
                self.next_road()
                self.progress = remainder
                if self.target is self.goals[0] or (self.current, self.target) in self.model.controls:
                    break
        self.x, self.y, self.height, tangent, self.pitch = self.track.pose(
            self.edge, self.progress, self.lateral)
        if distance > 0:
            lane_change = (self.lateral - old_lateral) * self.current.lanes[self.target] / 2
            direction = tangent + math.atan2(lane_change, distance)
            difference = (direction - self.angle + math.pi) % math.tau - math.pi
            self.d_angle = approach(0, difference, self.turn_rate * self.dt)
            self.angle += self.d_angle

        left = self.track.length(self.edge) - self.along()
        if at_goal:
            if self.speed == 0 and left < 1:
                self.reach_goal()
        elif crossing:
            if self.speed == 0 and left < stop_gap + 1:
                self.state = CEDIENDO

PARAMETERS = {
    "seed": 42,
    "dt": 1 / 60,               # segundos por paso
    "n_cars": 50,
    "two_stop_cars": 2,         # cuántos carros visitan 2 estacionamientos (el resto, 1)
    "green_time": 12,           # semáforo: verde de cada calle (s)
    "all_red_time": 5,          # semáforo: todo en rojo entre turnos (s)
    "parking_time": 6,          # segundos en cada estacionamiento
    "max_start_delay": 120,     # cada carro aparece al azar entre 0 y esto (s)
    "min_preference": 0.7,      # cada carro quiere ir entre el 70 %
    "max_preference": 1.2,      # y el 120 % de la velocidad de cada nodo
    "explore": 0.05,            # arrepentimiento: probabilidad de probar un plan al azar
    "forget": 0.8,              # arrepentimiento: cuánto se conserva de lo aprendido
    "road_memory": 0.2,         # cuánto pesa la velocidad más nueva de una calle
    "crowd_penalty": 3,         # segundos que suma cada carro que ya está en una calle
}

COLORS = ["red", "blue", "purple", "brown", "deeppink", "green",
          "orange", "teal", "olive", "navy", "gold", "gray"]


class City:

    def __init__(self, parameters=None):
        self.p = SimpleNamespace(**(PARAMETERS | (parameters or {})))
        self.random = random.Random(self.p.seed)
        self.nodes = NODES
        self.finished = False
        self.road_speed = {}        # (a, b) -> velocidad promedio reciente de esa calle (m/s)
        self.learners = {}          # (entrada, salida, paradas) -> Regret compartido
        self.lights, self.controls, self.heads = [], {}, []
        for name, pole, offset, approaches in LIGHTS:
            light = Stoplight(self.p, approaches, offset)
            self.lights.append(light)
            self.heads.extend((light, phase, head_position(pole, heading, roads, phase == 0))
                              for phase, (heading, roads) in enumerate(approaches.items()))
            for phase, roads in enumerate(light.approaches):
                for edge in roads:
                    self.controls[edge] = light, phase
        # los primeros `two_stop_cars` carros visitan 2 estacionamientos; los demás, 1
        self.cars = [
            Car(self, COLORS[i % len(COLORS)], 2 if i < self.p.two_stop_cars else 1)
            for i in range(self.p.n_cars)]

    def learner(self, start, exit, stops):
        """Regret compartido por todos los carros con el mismo tipo de viaje.
        Lo crea la primera vez que alguien lo pide, con los planes de ese viaje."""
        key = (start, exit, stops)
        if key not in self.learners:
            self.learners[key] = Regret(trip_plans(start, exit, stops), self.random,
                                        self.p.explore, self.p.forget)
        return self.learners[key]

    def save_speed(self, a, b, seconds):
        """Guarda qué tan rápido se recorrió la calle a -> b, contando lo que se esperó.

        velocidad medida = largo / segundos. Se mezcla con lo que ya había con un
        promedio móvil exponencial: v = (1 − m)·v_anterior + m·v_medida, con m = road_memory.
        Así lo reciente pesa más y lo viejo se va olvidando."""
        speed = road_length(a, b) / max(seconds, self.p.dt)
        old = self.road_speed.get((a, b), b.speed)
        self.road_speed[a, b] = (1 - self.p.road_memory) * old + self.p.road_memory * speed

    def route_time(self, route):
        """Preferencia de un plan: su tiempo estimado (s). Menos tiempo, más preferido.

        Por cada calle: largo / velocidad promedio (si nadie ha pasado, la del nodo),
        más crowd_penalty segundos por cada carro que ya está en ella. Así, una calle
        que se llena baja su preferencia aunque todavía sea rápida."""
        total = 0
        for a, b in zip(route, route[1:]):
            crowd = sum((c.current, c.target) == (a, b) for c in self.cars if c.state in ON_MAP)
            total += road_length(a, b) / self.road_speed.get((a, b), b.speed)
            total += self.p.crowd_penalty * crowd
        return total

    def step(self):
        if self.finished:
            return
        for light in self.lights:
            light.step()
        for car in self.cars:
            car.step()
        self.finished = all(car.state == TERMINADO for car in self.cars)


def head_position(pole, heading, roads, use_original):
    if use_original:
        x, z = traffic_map.world(pole)
    else:
        a, b = max(roads, key=lambda edge: road_length(*edge))
        dx, dz = heading
        along = min(3.8, road_length(a, b) * 0.35)
        x, z = b.x + dx * along + dz * 4.6, b.y + dz * along - dx * 4.6
    return x, z, math.atan2(heading[0], heading[1])


def create(n_cars=PARAMETERS["n_cars"], seed=PARAMETERS["seed"], start_delay=None):
    parameters = {"n_cars": n_cars, "seed": seed}
    if start_delay is not None:
        parameters["max_start_delay"] = start_delay
    return City(parameters)


def frame(city, steps):
    for _ in range(steps):
        city.step()
    cars = [(c.state in ON_MAP, c.x, c.height, c.y, c.angle, c.pitch,
             c.speed, c.accel, c.d_angle / c.dt) for c in city.cars]
    lights = [light.green_phase() == phase for light, phase, _ in city.heads]
    return cars, lights, city.finished


def scene(city):
    patches = sorted((a.x, a.y, b.x, b.y) for a, b in CONNECTORS)
    return city.p.dt, [position for _, _, position in city.heads], patches
