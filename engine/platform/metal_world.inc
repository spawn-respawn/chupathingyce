/* Shared by the color and shadow passes. No cache/tag dependencies. */
struct world_lighting
{
	float shadow[16], eye[4], sun[4], sunlight[4], points[16][8];
};
_Static_assert(sizeof(struct world_lighting) == 156*sizeof(float), "Metal lighting layout");

static bool copy_world(ChupaMetalRenderer *r, const struct chupa_scene3 *scene)
{
	for (size_t k=0; k<CHUPA_STREAM_COUNT; k++)
	{
		struct chupa_stream_data3 stream = scene->streams[k];
		if (!stream.count) continue;
		if (!stream.data || stream.count>chupa_stream_limit[k]) return SDL_SetError("Invalid scene stream");
		r->records[k] = [NSData dataWithBytes:stream.data length:stream.count*chupa_stream_width[k]*sizeof(float)];
		if (!r->records[k]) return SDL_SetError("Scene stream allocation failed");
		r->streams[k] = (struct chupa_stream_data3){(float *)r->records[k].bytes,stream.count};
	}
	const struct chupa_stream_data3 effects = r->streams[CHUPA_PARTICLES];
	for (size_t i=0; i<effects.count; i++)
	{
		const float *v = effects.data+12*i;
		if (!(v[9]>=1 && v[9]<=2048 && v[10]>=0 && v[10]+1<scene->texture_count))
			return SDL_SetError("Invalid particle emitter");
	}
	const struct chupa_stream_data3 programs = r->streams[CHUPA_PROGRAMS];
	for (size_t i=0; i<programs.count; i++)
	{
		const float *v = programs.data+CHUPA_PROGRAM_FLOATS*i;
		for (size_t j=0; j<4; j++)
			if (!(v[4+24*j]>=0 && v[4+24*j]<scene->texture_count))
				return SDL_SetError("Invalid map slot");
	}
	bool first = true;
	for (size_t i=0; i<scene->instance_count; i++)
	{
		const struct chupa_instance3 *instance = &scene->instances[i];
		const struct chupa_primitive3 *p = &scene->primitives[instance->primitive];
		if (p->material.surface.sky) continue;
		struct chupa_bounds3 box = chupa_world_bounds(p->bounds,instance->world);
		for (int j=0; j<3; j++)
		{
			if (first || box.min[j]<r->bounds.min[j]) r->bounds.min[j]=box.min[j];
			if (first || box.max[j]>r->bounds.max[j]) r->bounds.max[j]=box.max[j];
		}
		first=false;
	}
	return true;
}

static const float *zone_at(ChupaMetalRenderer *r, struct chupa_vec3 eye)
{
	struct chupa_stream_data3 planes = r->streams[CHUPA_PLANES], zones = r->streams[CHUPA_ZONES];
	size_t node=0;
	for (int depth=0; depth<512 && node<planes.count; depth++)
	{
		const float *p = planes.data+node*6;
		float child = p[eye.x*p[0]+eye.y*p[1]+eye.z*p[2]>=p[3] ? 5 : 4];
		if (child<=-2 && -child-2<zones.count) return zones.data+8*(size_t)(-child-2);
		if (!(child>=0 && child<planes.count)) return NULL;
		node=(size_t)child;
	}
	return NULL;
}

static void update_zone(ChupaMetalRenderer *r, struct chupa_vec3 eye, float elapsed)
{
	const float *zone = zone_at(r,eye);
	if (!zone) return;
	float blend = r->zoneSet ? 1.f-expf(-5.f*(elapsed-r->lastTime)) : 1.f;
	for (int i=0; i<6; i++) r->zone[i] += (zone[i]-r->zone[i])*blend;
	size_t index = (size_t)(zone-r->streams[CHUPA_ZONES].data)/8;
	if (index < r->streams[CHUPA_VOLUMES].count)
		memcpy(r->volume,r->streams[CHUPA_VOLUMES].data+index*10,sizeof(r->volume));
	r->zone[6]=zone[6];
	r->zone[7]=zone[7];
	r->zoneSet=true;
	r->lastTime=elapsed;
}

static void rotate_sky(ChupaMetalRenderer *r, float id, float elapsed, float world[16])
{
	struct chupa_stream_data3 keys = r->streams[CHUPA_SKY_ROTATION];
	if (keys.count<2 || keys.data[0]!=id) return;
	float frame=fmodf(elapsed*30.f,(float)(keys.count-1));
	size_t i=(size_t)frame;
	if (i+1>=keys.count) return;
	const float *a=keys.data+5*i+1;
	float q[4], length=0;
	for (int j=0;j<4;j++)
	{
		q[j]=a[j]+(frame-i)*(a[5+j]-a[j]);
		length+=q[j]*q[j];
	}
	if (!(length>1e-10f)) return;
	float x=q[0],y=q[1],z=q[2],w=q[3],s=2.f/length;
	float rotation[16]={1-s*(y*y+z*z),s*(x*y+w*z),s*(x*z-w*y),0,
		s*(x*y-w*z),1-s*(x*x+z*z),s*(y*z+w*x),0,
		s*(x*z+w*y),s*(y*z-w*x),1-s*(x*x+y*y),0,0,0,0,1};
	float result[16];
	chupa_matrix_product(rotation,world,result);
	memcpy(world,result,sizeof(result));
}

static struct world_lighting lighting(ChupaMetalRenderer *r, struct chupa_vec3 eye, float time)
{
	struct world_lighting result = {.eye={eye.x,eye.y,eye.z,0}};
	/* A bounded nearest-light list keeps fragment cost independent of level size. */
	float distances[16];
	size_t count=0;
	struct chupa_stream_data3 lights = r->streams[CHUPA_LIGHTS];
	for (size_t i=0;i<lights.count;i++)
	{
		const float *p=lights.data+i*8;
		float x=p[0]-eye.x,y=p[1]-eye.y,z=p[2]-eye.z;
		float d=x*x+y*y+z*z;
		size_t at=0;
		while (at<count && distances[at]<=d) at++;
		if (at==16) continue;
		if (count<16) count++;
		for (size_t j=count-1;j>at;j--)
		{
			distances[j]=distances[j-1];
			memcpy(result.points[j],result.points[j-1],sizeof(result.points[j]));
		}
		distances[at]=d;
		memcpy(result.points[at],p,sizeof(result.points[at]));
	}
	result.eye[3]=(float)count;
	if (!r->streams[CHUPA_PLANES].count) return result;
	/* Orthographic depth, Metal Z in [0,1]. The sun is supplemental to baked light. */
	float angle=.7f+.08f*sinf(time*.05f), pitch=asinf(.8f);
	result.sun[3]=.35f;
	for (int j=0;j<3;j++) result.sunlight[j]=1.f;
	struct chupa_stream_data3 suns = r->streams[CHUPA_SUNS];
	for (size_t i=0;i<suns.count;i++)
	{
		const float *s=suns.data+7*i;
		if (r->zoneSet && s[0]!=r->zone[6]) continue;
		angle=1.57079633f-s[1];
		pitch=s[2];
		memcpy(result.sunlight,s+3,3*sizeof(float));
		result.sun[3]=fminf(.6f,.2f*s[6]);
		break;
	}
	float x=cosf(angle), y=sinf(angle), z=sinf(pitch), h=cosf(pitch);
	float axis[3][3]={{-y,x,0},{-z*x,-z*y,h},{-h*x,-h*y,-z}};
	float center[3], extent=1;
	for (int j=0;j<3;j++)
	{
		center[j]=.5f*(r->bounds.min[j]+r->bounds.max[j]);
		extent=fmaxf(extent,r->bounds.max[j]-r->bounds.min[j]);
		result.sun[j]=-axis[2][j];
	}
	result.shadow[15]=1;
	result.shadow[14]=.5f;
	for (int row=0;row<3;row++)
		for (int j=0;j<3;j++)
		{
			float v=axis[row][j]*(row==2?.5f:1.f)/extent;
			result.shadow[4*j+row]=v;
			result.shadow[12+row]-=center[j]*v;
		}
	return result;
}

static bool render_shadow(ChupaMetalRenderer *r,id<MTLCommandBuffer> commands,
	const struct world_lighting *light,const struct chupa_draw_pose *poses)
{
	MTLRenderPassDescriptor *pass=[MTLRenderPassDescriptor renderPassDescriptor];
	pass.depthAttachment.texture=r->shadow;
	pass.depthAttachment.loadAction=MTLLoadActionClear;
	pass.depthAttachment.clearDepth=1;
	pass.depthAttachment.storeAction=MTLStoreActionStore;
	id<MTLRenderCommandEncoder> encoder=[commands renderCommandEncoderWithDescriptor:pass];
	if (!encoder) return SDL_SetError("Shadow encoder unavailable");
	[encoder setDepthStencilState:r->depthState];
	[encoder setDepthBias:1 slopeScale:1 clamp:0];
	[encoder setVertexBuffer:r->vertices offset:0 atIndex:0];
	const struct chupa_instance3 *instances=r->instances.bytes;
	const struct chupa_primitive3 *primitives=r->primitives.bytes;
	[encoder setRenderPipelineState:r->shadowPipeline];
	for (size_t i=0;i<r->instances.length/sizeof(*instances);i++)
	{
		const struct chupa_primitive3 *p=&primitives[instances[i].primitive];
		if (p->material.surface.sky || p->material.blend!=CHUPA_SOLID || (poses && poses[i].pose)) continue;
		float clip[16];
		chupa_matrix_product(light->shadow,poses ? poses[i].world.m : instances[i].world,clip);
		[encoder setVertexBytes:clip length:sizeof(clip) atIndex:1];
		[encoder setFragmentTexture:r->textures[p->material.texture] atIndex:0];
		[encoder setFragmentBytes:&p->material.cutoff length:sizeof(float) atIndex:0];
		[encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:p->first vertexCount:p->count];
	}
	[encoder endEncoding];
	return true;
}

static void draw_particles(ChupaMetalRenderer *r,id<MTLRenderCommandEncoder> encoder,
	const float matrix[16],struct chupa_vec3 eye,float elapsed,float aspect)
{
	struct chupa_stream_data3 effects=r->streams[CHUPA_PARTICLES];
	if (!effects.count) return;
	[encoder setRenderPipelineState:r->particlePipeline];
	[encoder setDepthStencilState:r->transparentDepth];
	[encoder setVertexBytes:matrix length:16*sizeof(float) atIndex:0];
	for (size_t i=0;i<effects.count;i++)
	{
		float v[15];
		memcpy(v,effects.data+i*12,12*sizeof(float));
		if (v[11]>0)
		{
			if (!r->zoneSet || v[11]!=r->zone[7]) continue;
			v[0]=eye.x; v[1]=eye.y; v[2]=eye.z;
		}
		v[12]=elapsed; v[13]=(float)i*318.17f; v[14]=1.f/aspect;
		[encoder setVertexBytes:v length:sizeof(v) atIndex:1];
		[encoder setFragmentTexture:r->textures[(size_t)v[10]+1] atIndex:0];
		[encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6*(size_t)v[9]];
	}
}
