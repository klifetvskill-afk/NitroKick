// citro3d-Backend
#include <3ds.h>
#include <citro3d.h>
#include <string.h>
#include <stdlib.h>
#include "gfx.h"
#include "tex.h"
#include "vshader_shbin.h"

static DVLB_s* s_dvlb;
static shaderProgram_s s_prog;
static int uProj, uMV, uLight, uMat, uLP, uFogP, uHemi, uUV;
static C3D_Tex s_extra[3];
static int s_boundTex = -1, s_uvMode = -1;
static float s_uvOff[2], s_hemi = 0.0f, s_rim = 0.0f;
static C3D_AttrInfo s_attr;
static C3D_Tex s_tex;
static M4 s_view;
static int s_mode = -1;
static unsigned s_fogCol;
static float s_amb = 0.45f, s_dif = 0.6f;

#define DYN_BYTES (1024 * 1024)
static u8* s_dyn[2];
static int s_dynFrame, s_dynUsed;

void gfx3ds_init(void) {
	s_dvlb = DVLB_ParseFile((u32*)vshader_shbin, vshader_shbin_size);
	shaderProgramInit(&s_prog);
	shaderProgramSetVsh(&s_prog, &s_dvlb->DVLE[0]);
	uProj = shaderInstanceGetUniformLocation(s_prog.vertexShader, "projection");
	uMV = shaderInstanceGetUniformLocation(s_prog.vertexShader, "modelView");
	uLight = shaderInstanceGetUniformLocation(s_prog.vertexShader, "lightVec");
	uMat = shaderInstanceGetUniformLocation(s_prog.vertexShader, "material");
	uLP = shaderInstanceGetUniformLocation(s_prog.vertexShader, "lightParams");
	uFogP = shaderInstanceGetUniformLocation(s_prog.vertexShader, "fogParams");
	uHemi = shaderInstanceGetUniformLocation(s_prog.vertexShader, "hemiUp");
	uUV = shaderInstanceGetUniformLocation(s_prog.vertexShader, "uvParams");
	AttrInfo_Init(&s_attr);
	AttrInfo_AddLoader(&s_attr, 0, GPU_FLOAT, 3);
	AttrInfo_AddLoader(&s_attr, 1, GPU_BYTE, 4);
	AttrInfo_AddLoader(&s_attr, 2, GPU_UNSIGNED_BYTE, 4);
	AttrInfo_AddLoader(&s_attr, 3, GPU_SHORT, 2);
	s_dyn[0] = linearAlloc(DYN_BYTES);
	s_dyn[1] = linearAlloc(DYN_BYTES);
}

void gfx3ds_exit(void) {
	C3D_TexDelete(&s_tex);
	shaderProgramFree(&s_prog);
	DVLB_Free(s_dvlb);
	linearFree(s_dyn[0]); linearFree(s_dyn[1]);
}

void gfx3ds_frame(void) { s_dynFrame ^= 1; s_dynUsed = 0; }

static inline u32 morton8(u32 x, u32 y) {
	return (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3);
}

void gfx_tex_init(const unsigned* rgba) {
	C3D_TexInitMipmap(&s_tex, TEX_SIZE, TEX_SIZE, GPU_RGBA8);
	static unsigned lvl[TEX_SIZE * TEX_SIZE], tmp[TEX_SIZE * TEX_SIZE];
	memcpy(lvl, rgba, sizeof(lvl));
	int w = TEX_SIZE;
	for (int l = 0; l <= s_tex.maxLevel; l++) {
		u32 size;
		u32* dst = (u32*)C3D_TexGetImagePtr(&s_tex, s_tex.data, l, &size);
		for (int y = 0; y < w; y++)
			for (int x = 0; x < w; x++)
				dst[((y >> 3) * (w >> 3) + (x >> 3)) * 64 + morton8(x & 7, y & 7)] = lvl[y * w + x];
		// naechste Stufe: 2x2-Mittel
		int nw = w / 2;
		if (nw < 1) break;
		for (int y = 0; y < nw; y++)
			for (int x = 0; x < nw; x++) {
				unsigned s[4] = { lvl[(2 * y) * w + 2 * x], lvl[(2 * y) * w + 2 * x + 1], lvl[(2 * y + 1) * w + 2 * x], lvl[(2 * y + 1) * w + 2 * x + 1] };
				unsigned o = 0;
				for (int c = 0; c < 4; c++) {
					unsigned sum = 0;
					for (int k = 0; k < 4; k++) sum += (s[k] >> (c * 8)) & 255;
					o |= ((sum + 2) / 4) << (c * 8);
				}
				tmp[y * nw + x] = o;
			}
		memcpy(lvl, tmp, nw * nw * 4);
		w = nw;
	}
	C3D_TexFlush(&s_tex);
	C3D_TexSetFilter(&s_tex, GPU_LINEAR, GPU_LINEAR);
	C3D_TexSetFilterMipmap(&s_tex, GPU_LINEAR);
	C3D_TexSetWrap(&s_tex, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
}

// Gepacktes GPU-Format (24 Byte statt 48): Position float, Normale/Farbe als Bytes, UV als Short
typedef struct { float x, y, z; s8 nx, ny, nz, pad; u8 r, g, b, a; s16 u, v; } GVtx;
static inline u8 ub(float f) { int i = (int)(f * 255 + 0.5f); return i < 0 ? 0 : (i > 255 ? 255 : i); }
static inline s8 sb(float f) { int i = (int)(f * 127 + (f < 0 ? -0.5f : 0.5f)); return i < -127 ? -127 : (i > 127 ? 127 : i); }
static void pack(GVtx* o, const Vtx* v, int n) {
	for (int i = 0; i < n; i++, o++, v++) {
		o->x = v->x; o->y = v->y; o->z = v->z;
		o->nx = sb(v->nx); o->ny = sb(v->ny); o->nz = sb(v->nz); o->pad = 0;
		o->r = ub(v->r); o->g = ub(v->g); o->b = ub(v->b); o->a = ub(v->a);
		o->u = (s16)(clampf(v->u, 0, 1) * 32767); o->v = (s16)(clampf(v->v, 0, 1) * 32767);
	}
}
// Welt-UV (Lava/Wasser): Bereich bis +-127, Aufloesung 1/256
static void packWorldUV(GVtx* o, const Vtx* v, int n) {
	for (int i = 0; i < n; i++, o++, v++) { o->u = (s16)clampf(v->u * 256, -32767, 32767); o->v = (s16)clampf(v->v * 256, -32767, 32767); }
}

void gfx_tex_extra(int id, const unsigned* rgba) {
	C3D_Tex* t = &s_extra[id];
	C3D_TexInit(t, 64, 64, GPU_RGBA8);
	u32* dst = (u32*)t->data;
	for (int y = 0; y < 64; y++)
		for (int x = 0; x < 64; x++)
			dst[((y >> 3) * 8 + (x >> 3)) * 64 + morton8(x & 7, y & 7)] = rgba[y * 64 + x];
	C3D_TexFlush(t);
	C3D_TexSetFilter(t, GPU_LINEAR, GPU_LINEAR);
	C3D_TexSetWrap(t, GPU_REPEAT, GPU_REPEAT);
}
void gfx_uv_offset(float u, float v) { s_uvOff[0] = u; s_uvOff[1] = v; s_uvMode = -1; }

void gfx_upload(Mesh* m) {
	if (m->gpu) linearFree(m->gpu);
	m->gpu = NULL;
	if (m->n == 0) return;
	size_t sz = sizeof(GVtx) * m->n;
	m->gpu = linearAlloc(sz);
	if (!m->gpu) return;
	pack((GVtx*)m->gpu, m->v, m->n);
	if (m->tex) packWorldUV((GVtx*)m->gpu, m->v, m->n);
	GSPGPU_FlushDataCache(m->gpu, sz);
	// CPU-Kopie wird nicht mehr gebraucht (Logik nutzt das Zellraster): Speicher sparen
	free(m->v); m->v = NULL; m->cap = 0;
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
	Mtx_PerspTilt(&proj, C3D_AngleFromDegrees(fovy), C3D_AspectRatioTop, 0.25f, 220.0f, false);
	C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uProj, &proj);
	V3 l = v3norm(m4dir(view, lightDir));
	C3D_FVUnifSet(GPU_VERTEX_SHADER, uLight, l.x, l.y, l.z, 0);
	C3D_TexBind(0, &s_tex);
	s_boundTex = 0; s_uvMode = -1;
	{ V3 up = v3norm(m4dir(view, v3(0, 1, 0))); C3D_FVUnifSet(GPU_VERTEX_SHADER, uHemi, up.x, up.y, up.z, 0); }
	C3D_CullFace(GPU_CULL_NONE);
	C3D_StencilTest(false, GPU_ALWAYS, 0, 0xFF, 0);
	s_mode = -1;
	gfx_mode(GM_OPAQUE);
	C3D_FVUnifSet(GPU_VERTEX_SHADER, uFogP, 0, 0, 0, 0);
}

static void setupEnv(void) {
	C3D_TexEnv* e0 = C3D_GetTexEnv(0);
	C3D_TexEnvInit(e0);
	C3D_TexEnv* e1 = C3D_GetTexEnv(1);
	C3D_TexEnvInit(e1);
	for (int i = 2; i < 6; i++) C3D_TexEnvInit(C3D_GetTexEnv(i));
	if (s_mode == GM_OPAQUE) {
		C3D_TexEnvSrc(e0, C3D_RGB, GPU_TEXTURE0, GPU_PRIMARY_COLOR, 0);
		C3D_TexEnvFunc(e0, C3D_RGB, GPU_MODULATE);
		C3D_TexEnvSrc(e0, C3D_Alpha, GPU_TEXTURE0, 0, 0);
		C3D_TexEnvFunc(e0, C3D_Alpha, GPU_REPLACE);
		// Nebel: prev * a + nebel * (1 - a), a = Vertex-Alpha
		C3D_TexEnvSrc(e1, C3D_RGB, GPU_PREVIOUS, GPU_CONSTANT, GPU_PRIMARY_COLOR);
		C3D_TexEnvOpRgb(e1, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_ALPHA);
		C3D_TexEnvFunc(e1, C3D_RGB, GPU_INTERPOLATE);
		C3D_TexEnvSrc(e1, C3D_Alpha, GPU_PREVIOUS, 0, 0);
		C3D_TexEnvFunc(e1, C3D_Alpha, GPU_REPLACE);
		u32 fc = ((s_fogCol >> 16) & 255) | (s_fogCol & 0xFF00) | ((s_fogCol & 255) << 16) | 0xFF000000;
		C3D_TexEnvColor(e1, fc);
	} else {
		C3D_TexEnvSrc(e0, C3D_Both, GPU_TEXTURE0, GPU_PRIMARY_COLOR, 0);
		C3D_TexEnvFunc(e0, C3D_Both, GPU_MODULATE);
		C3D_TexEnvSrc(e1, C3D_Both, GPU_PREVIOUS, 0, 0);
		C3D_TexEnvFunc(e1, C3D_Both, GPU_REPLACE);
	}
}

void gfx_fog(unsigned color, float start, float end) {
	s_fogCol = color;
	if (end > start) C3D_FVUnifSet(GPU_VERTEX_SHADER, uFogP, 1.0f / (end - start), -start, 1, 0);
	else C3D_FVUnifSet(GPU_VERTEX_SHADER, uFogP, 0, 0, 0, 0);
	if (s_mode == GM_OPAQUE) setupEnv();
}

void gfx_mode(int mode) {
	if (mode == s_mode) return;
	s_mode = mode;
	setupEnv();
	if (mode == GM_OPAQUE) {
		C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_ALL);
		C3D_AlphaTest(true, GPU_GREATER, 0x80);
		C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_ONE, GPU_ZERO, GPU_ONE, GPU_ZERO);
	} else {
		C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_COLOR);
		C3D_AlphaTest(false, GPU_ALWAYS, 0);
		if (mode == GM_ADD) C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE, GPU_SRC_ALPHA, GPU_ONE);
		else C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
	}
}

void gfx_light(float amb, float dif) { s_amb = amb; s_dif = dif; s_hemi = 0.12f; s_rim = 0.25f; }
void gfx_light_ex(float amb, float dif, float hemi, float rim) { s_amb = amb; s_dif = dif; s_hemi = hemi; s_rim = rim; }
int gfx_get_mode(void) { return s_mode; }

static void setTex(int tex) {
	if (tex != s_boundTex) { C3D_TexBind(0, tex ? &s_extra[tex] : &s_tex); s_boundTex = tex; }
	int mode = tex ? 1 : 0;
	if (mode != s_uvMode) {
		if (mode) C3D_FVUnifSet(GPU_VERTEX_SHADER, uUV, 1 / 256.0f, 1 / 256.0f, s_uvOff[0], s_uvOff[1]);
		else C3D_FVUnifSet(GPU_VERTEX_SHADER, uUV, 1 / 32767.0f, 1 / 32767.0f, 0, 0);
		s_uvMode = mode;
	}
}

static void drawBuf(void* buf, int n, const M4* model, unsigned tint, float alpha, int lit) {
	M4 mv = model ? m4mul(&s_view, model) : s_view;
	C3D_Mtx cm;
	toC3D(&cm, &mv);
	C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uMV, &cm);
	C3D_FVUnifSet(GPU_VERTEX_SHADER, uMat, colR(tint), colG(tint), colB(tint), alpha);
	if (lit) C3D_FVUnifSet(GPU_VERTEX_SHADER, uLP, s_amb, s_dif, s_hemi, s_rim);
	else C3D_FVUnifSet(GPU_VERTEX_SHADER, uLP, 1.0f, 0.0f, 0, 0);
	C3D_BufInfo* bi = C3D_GetBufInfo();
	BufInfo_Init(bi);
	BufInfo_Add(bi, buf, sizeof(GVtx), 4, 0x3210);
	C3D_DrawArrays(GPU_TRIANGLES, 0, n);
}

void gfx_draw(const Mesh* m, const M4* model, unsigned tint, float alpha, int lit) {
	if (!m->gpu || m->n == 0) return;
	setTex(m->tex);
	drawBuf(m->gpu, m->n, model, tint, alpha, lit);
}

void gfx_draw_verts(const Vtx* v, int n, unsigned tint, float alpha) {
	size_t sz = sizeof(GVtx) * n;
	if (n <= 0 || s_dynUsed + sz > DYN_BYTES) return;
	u8* dst = s_dyn[s_dynFrame] + s_dynUsed;
	pack((GVtx*)dst, v, n);
	setTex(0);
	GSPGPU_FlushDataCache(dst, sz);
	s_dynUsed += (sz + 15) & ~15;
	drawBuf(dst, n, NULL, tint, alpha, 0);
}
