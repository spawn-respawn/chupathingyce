"""Cook a small playable encounter from a verified local Xbox Blood Gulch cache."""
import json
import struct
from typing import Any

import numpy as np

if __package__:
    from . import halo_objects, halo_visuals, halo_world
else:
    import halo_objects
    import halo_visuals
    import halo_world


def bind(section, cache, scenario, output):
    decoder = halo_visuals.Visuals(cache)
    tags = {(kind, name): (i, offset) for i, (kind, name, offset) in enumerate(cache.tags)}

    def decode(ref) -> dict[str, Any]:
        kind = ref['type']
        _, offset = tags[kind, ref['path']]
        data = decoder.parameters(decoder.parse('jpt_' if kind == 'jpt!' else kind, offset), {})
        if not isinstance(data, dict):
            raise ValueError(f'invalid definition: {ref}')
        return data

    def asset(ref):
        return halo_objects.identity(ref['type'], ref['path'])

    placements = []
    selected = None
    for index, record in enumerate(cache.array(scenario+900, 144)):
        slot = cache.u32(record+92) & 65535
        if slot == 65535:
            continue
        kind, name, _ = cache.tags[slot]
        if kind != 'itmc':
            raise ValueError('expected item collection')
        collection = {'type': kind, 'path': name}
        options = decode(collection)['item_permutations']
        x, y, z, yaw = struct.unpack_from('<4f', cache.data, record+64)
        placements.append({'index': index, 'collection': asset(collection), 'position': [x, y, z],
                           'yaw': yaw, 'items': [{'weight': o['weight'], 'asset': asset(o['item'])}
                                                 for o in options]})
        if len(options) == 1 and options[0]['item']['path'] == r'weapons\assault rifle\assault rifle' and x > 80:
            selected = options[0]['item'], placements[-1]
    if not selected:
        raise ValueError('missing red base pickup')
    ref, pickup = selected
    equipment = decode(ref)
    attrs = equipment['weap_attrs']
    trigger = attrs['triggers'][0]
    projectile = trigger['projectile']['projectile']
    shot = decode(projectile)['proj_attrs']
    impact = shot['physics']['impact_damage']
    actor = {'type': 'bipd', 'path': r'characters\cyborg_mp\cyborg_mp'}
    body = decode(actor)
    bounds = body['bipd_attrs']['camera_collision_and_autoaim']
    collision = decode(body['obje_attrs']['collision_model'])
    # The practice opponent is a demo entity, not an authored multiplayer spawn.
    target = [pickup['position'][0], pickup['position'][1]-2.6, pickup['position'][2]]
    runtime = {'version': 1, 'spawn': 22, 'equipment': placements,
               'pickup': {'definition': asset(ref), 'placement': pickup['index'], 'position': pickup['position'],
                          'rounds': attrs['magazines'][0]['rounds_loaded_maximum'],
                          'rate': trigger['firing']['rounds_per_second']['from'], 'projectile': asset(projectile)},
               'projectile': {'id': asset(projectile), 'speed_per_tick': shot['physics']['initial_velocity'],
                              'range': shot['detonation']['maximum_range'], 'impact': asset(impact),
                              'damage': decode(impact)['damage']['damage_lower_bound']},
               'target': {'definition': asset(actor), 'position': target, 'radius': bounds['collision_radius'],
                          'height': bounds['standing_collision_height'],
                          'health': collision['body']['maximum_body_vitality'],
                          'shield': collision['shield']['maximum_shield_vitality']}}
    doc = section.out.doc
    first = sum(len(doc['meshes'][node['mesh']]['primitives']) for node in doc['nodes'] if 'mesh' in node)
    bindings = []
    for role, model, point, yaw in [
        (1, equipment['obje_attrs']['model'], pickup['position'], pickup['yaw']),
        (2, body['obje_attrs']['model'], target, np.pi/2),
        (3, attrs['interface']['first_person_model'], [0, 0, -500], 0),
    ]:
        mesh, _ = halo_world.add_mesh(section, tags['mode', model['path']][0], cache)
        matrix = halo_world.transform(np.array(point), (yaw, 0, 0))
        node = section.out.add('nodes', {'mesh': mesh, 'matrix': matrix, 'name': asset(model)})
        doc['scenes'][0]['nodes'].append(node)
        count = len(doc['meshes'][mesh]['primitives'])
        bindings.append([role, first, count])
        first += count
    halo_world.stream(section.out, 'bindings', bindings)
    output.write_text(json.dumps(runtime, allow_nan=False, indent=2) + '\n', encoding='utf-8')
