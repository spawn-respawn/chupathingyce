/* Both native adapters consume the same triangle-list, scene and skin entry points. */
struct chupa_renderer3 *chupa_renderer3_skinned(struct chupa_host *host,
	const struct chupa_scene3 *scene, struct chupa_skin_stream stream, bool readback)
{
	return scene ? open_scene(host,scene,true,readback,&stream) : NULL;
}

struct chupa_renderer3 *chupa_renderer3_scene(struct chupa_host *host, const struct chupa_scene3 *scene, bool readback)
{
	return scene ? open_scene(host, scene, true, readback, NULL) : NULL;
}

struct chupa_renderer3 *chupa_renderer3_open(struct chupa_host *host, const struct chupa_mesh3 *mesh,
	struct chupa_texture3 texture, bool readback)
{
	if (!mesh || !mesh->vertices || !mesh->count || mesh->count > mesh->capacity)
		return NULL;
	struct chupa_primitive3 p = {.count = mesh->count, .material = {.base_color={1,1,1}, .opacity=1}};
	for (size_t i = 0; i < mesh->count; i++)
	{
		struct chupa_vec3 v = mesh->vertices[i].position;
		float xyz[] = {v.x,v.y,v.z};
		for (int axis = 0; axis < 3; axis++)
		{
			if (!i || xyz[axis] < p.bounds.min[axis]) p.bounds.min[axis] = xyz[axis];
			if (!i || xyz[axis] > p.bounds.max[axis]) p.bounds.max[axis] = xyz[axis];
		}
	}
	struct chupa_instance3 instance = {0,{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1}};
	struct chupa_scene3 scene = {*mesh, &texture, &p, &instance, 1, 1, 1, {{0}}, false, NULL, 0};
	return open_scene(host, &scene, false, readback, NULL);
}
