// citro3d-Backend
#include <3ds.h>
#include <citro3d.h>
#include <string.h>
#include "gfx.h"
#include "vshader_shbin.h"

static DVLB_s* s_dvlb;
static shaderProgram_s s_prog;
static int uProj, uMV, uLight, uMat, uLP, uSky, uGnd, uUp, uFogC, uFogP;
static float s_fogMax = 0;
static C3D_AttrInfo s_attr;
static M4 s_view;
static int s_blend;

void gfx3ds_init(void) {
	s_dvlb = DVLB_ParseFile((u32*)vshader_shbin, vshader_shbin_size);
	shaderProgramInit(&s_prog);
	shaderProgramSetVsh(&s_prog, &s_dvlb->DVLE[0]);
	uProj = shaderInstanceGetUniformLocation(s_prog.vertexShader, "projection");
	uMV = shaderInstanceGetUniformLocation(s_prog.vertexShader, "modelView");
	uLight = shaderInstanceGetUniformLocation(s_prog.vertexShader, "lightVec");
	uMat = shaderInstanceGetUniformLocation(s_prog.vertexShader, "material");
	uLP = shaderInstanceGetUniformLocation(s_prog.vertexShader, "lightParams");
	uSky = shaderInstanceGetUniformLocation(s_prog.vertexShader, "skyAmb");
	uGnd = shaderInstanceGetUniformLocation(s_prog.vertexShader, "gndAmb");
	uUp = shaderInstanceGetUniformLocation(s_prog.vertexShader, "upVec");
	uFogC = shaderInstanceGetUniformLocation(s_prog.vertexShader, "fogColor");
	uFogP = shaderInstanceGetUniformLocation(s_prog.vertexShader, "fogParams");
	AttrInfo_Init(&s_attr);
	AttrInfo_AddLoader(&s_attr, 0, GPU_FLOAT, 3);
	AttrInfo_AddLoader(&s_attr, 1, GPU_FLOAT, 3);
	AttrInfo_AddLoader(&s_attr, 2, GPU_FLOAT, 4);
}

void gfx3ds_exit(void) {
	shaderProgramFree(&s_prog);
	DVLB_Free(s_dvlb);
}

void gfx_upload(Mesh* m) {
	if (m->gpu) linearFree(m->gpu);
	m->gpu = NULL;
	if (m->n == 0) return;
	size_t sz = sizeof(Vtx) * m->n;
	m->gpu = linearAlloc(sz);
	if (!m->gpu) return;
	memcpy(m->gpu, m->v, sz);
	GSPGPU_FlushDataCache(m->gpu, sz);
}

void gfx_release(Mesh* m) {
	if (m->gpu) linearFree(m->gpu);
	m->gpu = NULL;
}

static void toC3D(C3D_Mtx* out, const M4* m) {
	for (int i = 0; i < 4; i++) {
		out->r[i].x = m->m[i * 4 + 0];
		out->r[i].y = m->m[i * 4 + 1];
		out->r[i].z = m->m[i * 4 + 2];
		out->r[i].w = m->m[i * 4 + 3];
	}
}

void gfx_begin3d(const M4* view, float fovy, V3 lightDir) {
	s_view = *view;
	C3D_BindProgram(&s_prog);
	C3D_SetAttrInfo(&s_attr);
	C3D_Mtx proj;
	Mtx_PerspTilt(&proj, C3D_AngleFromDegrees(fovy), C3D_AspectRatioTop, 0.5f, 300.0f, false);
	C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uProj, &proj);
	V3 l = v3norm(m4dir(view, lightDir));
	C3D_FVUnifSet(GPU_VERTEX_SHADER, uLight, l.x, l.y, l.z, 0);
	V3 up = v3norm(m4dir(view, v3(0, 1, 0)));
	C3D_FVUnifSet(GPU_VERTEX_SHADER, uUp, up.x, up.y, up.z, 0);
	gfx_set_env(0x9AA6BF, 0x5A5650, 0x000000, 1000, 0, 0); // Standard: kein Nebel

	C3D_TexEnv* env = C3D_GetTexEnv(0);
	C3D_TexEnvInit(env);
	C3D_TexEnvSrc(env, C3D_Both, GPU_PRIMARY_COLOR, GPU_PRIMARY_COLOR, GPU_PRIMARY_COLOR);
	C3D_TexEnvFunc(env, C3D_Both, GPU_REPLACE);
	for (int i = 1; i < 6; i++) C3D_TexEnvInit(C3D_GetTexEnv(i));

	C3D_CullFace(GPU_CULL_NONE);
	C3D_AlphaTest(false, GPU_ALWAYS, 0);
	C3D_StencilTest(false, GPU_ALWAYS, 0, 0xFF, 0);
	C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_ALL);
	C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
	s_blend = 0;
}

void gfx_set_env(unsigned sky, unsigned gnd, unsigned fog, float fogStart, float fogDensity, float fogMax) {
	C3D_FVUnifSet(GPU_VERTEX_SHADER, uSky, colR(sky), colG(sky), colB(sky), 0);
	C3D_FVUnifSet(GPU_VERTEX_SHADER, uGnd, colR(gnd), colG(gnd), colB(gnd), 0);
	C3D_FVUnifSet(GPU_VERTEX_SHADER, uFogC, colR(fog), colG(fog), colB(fog), 0);
	C3D_FVUnifSet(GPU_VERTEX_SHADER, uFogP, -fogDensity, -fogStart * fogDensity, 0, 0);
	s_fogMax = fogMax;
}

void gfx_blend(int on) {
	s_blend = on;
	C3D_DepthTest(true, GPU_GREATER, on ? GPU_WRITE_COLOR : GPU_WRITE_ALL);
}

void gfx_draw(const Mesh* m, const M4* model, unsigned tint, float alpha, int lit) {
	if (!m->gpu || m->n == 0) return;
	M4 mv = model ? m4mul(&s_view, model) : s_view;
	C3D_Mtx cm;
	toC3D(&cm, &mv);
	C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uMV, &cm);
	C3D_FVUnifSet(GPU_VERTEX_SHADER, uMat, colR(tint), colG(tint), colB(tint), alpha);
	if (lit == GFX_LIT) C3D_FVUnifSet(GPU_VERTEX_SHADER, uLP, 1.0f, 0.55f, s_fogMax, 0);
	else C3D_FVUnifSet(GPU_VERTEX_SHADER, uLP, 0, 0, lit == GFX_NOFOG ? 0 : s_fogMax * 0.8f, 1.0f);
	C3D_BufInfo* bi = C3D_GetBufInfo();
	BufInfo_Init(bi);
	BufInfo_Add(bi, m->gpu, sizeof(Vtx), 3, 0x210);
	C3D_DrawArrays(GPU_TRIANGLES, 0, m->n);
}
