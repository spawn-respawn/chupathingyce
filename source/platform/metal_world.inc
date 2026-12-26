_Static_assert(sizeof(struct chupa_lighting3) == 156*sizeof(float), "Metal lighting layout");

static void draw_geometry(ChupaMetalRenderer *r, id<MTLRenderCommandEncoder> encoder,
	const struct chupa_primitive3 *p)
{
	if (r->indices)
		[encoder drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:p->count
			indexType:MTLIndexTypeUInt32 indexBuffer:r->indices
			indexBufferOffset:p->first*sizeof(uint32_t)];
	else
		[encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:p->first vertexCount:p->count];
}

static bool render_shadow(ChupaMetalRenderer *r, id<MTLCommandBuffer> commands,
	struct chupa_frame3 *frame)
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
	if (r->influences) [encoder setVertexBuffer:r->influences offset:0 atIndex:3];
	struct chupa_packet3 packet;
	while (chupa_frame3_shadow(frame,&packet))
	{
		const struct chupa_pose *pose = packet.pose;
		[encoder setRenderPipelineState:r->shadowPipeline[pose != NULL]];
		if (pose)
			[encoder setVertexBytes:pose->skin length:pose->count*sizeof(*pose->skin) atIndex:4];
		const struct chupa_primitive3 *p = packet.primitive;
		[encoder setVertexBytes:packet.clip length:sizeof(packet.clip) atIndex:1];
		[encoder setFragmentTexture:r->textures[p->material.texture] atIndex:0];
		[encoder setFragmentBytes:&p->material.cutoff length:sizeof(float) atIndex:0];
		draw_geometry(r,encoder,p);
	}
	[encoder endEncoding];
	return true;
}

static void render_color(ChupaMetalRenderer *r, id<MTLRenderCommandEncoder> encoder,
	struct chupa_frame3 *frame)
{
	const float *matrix = frame->matrix;
	float elapsed = frame->elapsed;
	[encoder setFragmentTexture:r->shadow atIndex:8];
	[encoder setFragmentBytes:&frame->light length:sizeof(frame->light) atIndex:3];
	[encoder setFragmentBytes:frame->volume length:sizeof(frame->volume) atIndex:4];
	struct chupa_packet3 packet;
	enum chupa_pass3 previous = CHUPA_PASS_SHADOW;
	while (chupa_frame3_color(frame,&packet))
	{
		if (previous != packet.pass)
		{
			previous = packet.pass;
			[encoder setDepthStencilState:previous == CHUPA_PASS_OPAQUE ? r->depthState : r->transparentDepth];
		}
		const struct chupa_primitive3 *p = packet.primitive;
		const struct chupa_material3 *mat = &p->material;
		const struct chupa_pose *pose = packet.pose;
		bool transparent = mat->blend != CHUPA_SOLID;
		[encoder setRenderPipelineState:r->pipeline[mat->blend][pose != NULL]];
		if (pose)
			[encoder setVertexBytes:pose->skin length:pose->count*sizeof(*pose->skin) atIndex:4];
		[encoder setVertexBytes:packet.clip length:sizeof(packet.clip) atIndex:1];
		[encoder setVertexBytes:p->material.base_color length:sizeof(p->material.base_color) atIndex:2];
		[encoder setVertexBytes:packet.relative length:sizeof(packet.relative) atIndex:5];
		[encoder setVertexBytes:&mat->surface.sky length:sizeof(float) atIndex:6];
		float params[] = {mat->emissive[0],mat->emissive[1],mat->emissive[2],mat->opacity,
			mat->cutoff,transparent,mat->lightmap != 0,elapsed,mat->reflection != 0,
			mat->layers[0] != 0,mat->layers[1] != 0,mat->blend == CHUPA_ADDITIVE,
				mat->program,mat->normal!=0,mat->bump_scale[0],mat->bump_scale[1],
			matrix[3],matrix[7],matrix[11]}; /* clip W row is camera forward */
		[encoder setFragmentBytes:&packet.surface length:sizeof(packet.surface) atIndex:1];
		const float *program = packet.program;
		[encoder setFragmentBytes:program length:CHUPA_PROGRAM_FLOATS*sizeof(float) atIndex:2];
		for (size_t slot=0;slot<4;slot++)
			[encoder setFragmentTexture:r->textures[(size_t)program[4+24*slot]] atIndex:9+slot];
		[encoder setFragmentTexture:r->textures[mat->normal] atIndex:7];
		[encoder setFragmentBytes:params length:sizeof(params) atIndex:0];
		[encoder setFragmentTexture:r->textures[mat->texture] atIndex:0];
		[encoder setFragmentTexture:r->textures[mat->lightmap] atIndex:1];
		[encoder setFragmentTexture:r->textures[mat->glow_mask ? mat->glow_mask : mat->emission] atIndex:2];
		[encoder setFragmentTexture:r->textures[mat->reflection] atIndex:3];
		[encoder setFragmentTexture:r->textures[mat->layers[0]] atIndex:4];
		[encoder setFragmentTexture:r->textures[mat->layers[1]] atIndex:5];
		[encoder setFragmentTexture:r->textures[mat->specular] atIndex:6];
		draw_geometry(r,encoder,p);
	}
}

static void draw_particles(ChupaMetalRenderer *r, id<MTLRenderCommandEncoder> encoder,
	struct chupa_frame3 *frame, float aspect)
{
	float v[15];
	size_t i;
	if (!chupa_frame3_particle(frame,v,&i)) return;
	[encoder setRenderPipelineState:r->particlePipeline];
	[encoder setDepthStencilState:r->transparentDepth];
	[encoder setVertexBytes:frame->matrix length:sizeof(frame->matrix) atIndex:0];
	do
	{
		v[12]=frame->elapsed; v[13]=(float)i*318.17f; v[14]=1.f/aspect;
		[encoder setVertexBytes:v length:sizeof(v) atIndex:1];
		[encoder setFragmentTexture:r->textures[(size_t)v[10]+1] atIndex:0];
		[encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:6*(size_t)v[9]];
	} while (chupa_frame3_particle(frame,v,&i));
}
