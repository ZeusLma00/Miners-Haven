// 3D fishing: the GPU side. Geometry comes from fish3d_geom.c (shared with
// the PC preview tool), rebuilt once a frame into one linear buffer and
// drawn with fish3d.v.pica (position + color).
#include "fish3d.h"
#include "fish3d_shbin.h"
#include <string.h>

#define F3_MAX_VERTS 32000          // ~900 KB of linear memory: you + 3 teammates all landing big Drip fish at once

Fish3DState fish3dState = { .species = -1, .showSp = -1, .castDist = 5 };
F3Angler    fish3dOthers[F3_MAX_OTHERS];

static DVLB_s*         dvlb;
static shaderProgram_s prog;
static int             locProj, locView;
static F3Vtx*          vbo;
static F3Lists         lists;
static int             builtFrame = -1;
static bool            ready;

void fish3dInit(void) {
    if (ready) return;
    dvlb = DVLB_ParseFile((u32*)fish3d_shbin, fish3d_shbin_size);
    shaderProgramInit(&prog);
    shaderProgramSetVsh(&prog, &dvlb->DVLE[0]);
    locProj = shaderInstanceGetUniformLocation(prog.vertexShader, "projection");
    locView = shaderInstanceGetUniformLocation(prog.vertexShader, "modelView");
    vbo = (F3Vtx*)linearAlloc(sizeof(F3Vtx) * F3_MAX_VERTS);
    memset(&lists, 0, sizeof(lists));
    ready = vbo != NULL;
}

void fish3dExit(void) {
    if (vbo) linearFree(vbo);
    vbo = NULL;
    if (dvlb) { shaderProgramFree(&prog); DVLB_Free(dvlb); dvlb = NULL; }
    ready = false;
}

static void build(const C3D_Mtx* view, const Fish3DView* v) {
    if (v->frame == builtFrame) return;           // once per frame: both eyes draw the same vertices
    builtFrame = v->frame;
    // the camera's right / up axes are the first two rows of the view matrix
    float r[3] = { view->r[0].x, view->r[0].y, view->r[0].z };
    float u[3] = { view->r[1].x, view->r[1].y, view->r[1].z };
    f3Build(vbo, F3_MAX_VERTS, v, &fish3dState, fish3dOthers, r, u, &lists);
    GSPGPU_FlushDataCache(vbo, sizeof(F3Vtx) * lists.total);
}

static void bindState(const C3D_Mtx* proj, const C3D_Mtx* view) {
    C3D_BindProgram(&prog);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, locProj, proj);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, locView, view);

    C3D_AttrInfo* attr = C3D_GetAttrInfo();
    AttrInfo_Init(attr);
    AttrInfo_AddLoader(attr, 0, GPU_FLOAT, 3);    // v0 = position
    AttrInfo_AddLoader(attr, 1, GPU_FLOAT, 4);    // v1 = color
    C3D_BufInfo* buf = C3D_GetBufInfo();
    BufInfo_Init(buf);
    BufInfo_Add(buf, vbo, sizeof(F3Vtx), 2, 0x10);

    C3D_TexEnv* env = C3D_GetTexEnv(0);
    C3D_TexEnvInit(env);
    C3D_TexEnvSrc(env, C3D_Both, GPU_PRIMARY_COLOR, GPU_PRIMARY_COLOR, GPU_PRIMARY_COLOR);
    C3D_TexEnvFunc(env, C3D_Both, GPU_REPLACE);
    for (int i = 1; i < 6; i++) C3D_TexEnvInit(C3D_GetTexEnv(i));   // the rest pass it straight through

    C3D_CullFace(GPU_CULL_NONE);
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
}

static void drawRange(const F3Range* r, bool alpha) {
    if (r->count <= 0) return;
    // solid parts write depth; see-through parts test against it but don't write it
    C3D_DepthTest(true, GPU_GREATER, alpha ? GPU_WRITE_COLOR : GPU_WRITE_ALL);
    C3D_DrawArrays(GPU_TRIANGLES, r->start, r->count);
}

void fish3dDrawUnder(const C3D_Mtx* proj, const C3D_Mtx* view, const Fish3DView* v) {
    if (!ready) return;
    build(view, v);
    bindState(proj, view);
    drawRange(&lists.underOpaque, false);
    drawRange(&lists.underAlpha, true);
}

void fish3dDrawOver(const C3D_Mtx* proj, const C3D_Mtx* view, const Fish3DView* v) {
    if (!ready) return;
    build(view, v);
    bindState(proj, view);
    drawRange(&lists.overOpaque, false);
    drawRange(&lists.overAlpha, true);
}

void fish3dCamera(const Fish3DView* v, float eye[3], float target[3]) {
    f3Camera(v, &fish3dState, eye, target);
}
