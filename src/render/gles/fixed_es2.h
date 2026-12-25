
#pragma once
namespace fx {
bool es2 = false;

#define FX_BOTH(X) X(BindBuffer) X(BindTexture) X(BlendFunc) X(BufferData) X(Clear) X(ClearColor) X(ClearDepthf) \
    X(DeleteBuffers) X(DepthFunc) X(DepthMask) X(DepthRangef) X(Disable) X(DrawArrays) X(Enable) X(Finish) X(FrontFace) \
    X(GenBuffers) X(GenTextures) X(GetString) X(PixelStorei) X(ReadPixels) X(Scissor) X(TexImage2D) X(TexSubImage2D) X(TexParameteri) X(Viewport)
#define X(n) decltype(&::gl##n) n = 0;
FX_BOTH(X)
#undef X

typedef unsigned int U; typedef const char* Str;
#define FX_ES2(X) \
    X(U, CreateShader, (U)) X(void, ShaderSource, (U, int, const Str*, const int*)) X(void, CompileShader, (U)) \
    X(void, GetShaderiv, (U, U, int*)) X(void, GetShaderInfoLog, (U, int, int*, char*)) X(U, CreateProgram, ()) \
    X(void, AttachShader, (U, U)) X(void, BindAttribLocation, (U, U, Str)) X(void, LinkProgram, (U)) \
    X(void, GetProgramiv, (U, U, int*)) X(void, UseProgram, (U)) X(int, GetUniformLocation, (U, Str)) \
    X(void, Uniform1f, (int, float)) X(void, Uniform1i, (int, int)) X(void, Uniform3fv, (int, int, const float*)) \
    X(void, UniformMatrix3fv, (int, int, unsigned char, const float*)) \
    X(void, UniformMatrix4fv, (int, int, unsigned char, const float*)) X(void, EnableVertexAttribArray, (U)) \
    X(void, DisableVertexAttribArray, (U)) X(void, VertexAttribPointer, (U, int, U, unsigned char, int, const void*)) \
    X(void, VertexAttrib4f, (U, float, float, float, float)) X(void, BlendColor, (float, float, float, float))
#define X(r, n, a) r (*n) a = 0;
FX_ES2(X)
#undef X

enum { A_POS, A_COL, A_NRM, A_UV };
struct Mat { float m[16]; };
Mat mat[3];
int mode = 1;
bool alphaTest, fog, lighting, tex2d, light[4], added = false, plainEnv = true;
GLenum alphaFunc = GL_ALWAYS;
float alphaRef, fogStart, fogEnd = 1, bias, gammaExp = 1;
float fogCol[4], ambient[4], envCol[4], lightDir[12], lightCol[12];

struct Prog { U id; int P, MV, N, T, tex, ambient, ld, lc, fog, fogRange, ref, env, bias, gamma; };
std::map<unsigned int, Prog> progs;
U cur = 0;

void mul(const float* b) {
    float* a = mat[mode].m, o[16];
    for (int c = 0; c < 4; c++)
        for (int r = 0; r < 4; r++) o[c * 4 + r] = a[r] * b[c * 4] + a[4 + r] * b[c * 4 + 1] + a[8 + r] * b[c * 4 + 2] + a[12 + r] * b[c * 4 + 3];
    memcpy(a, o, sizeof o);
}
void ident(float* m) { for (int i = 0; i < 16; i++) m[i] = i % 5 == 0; }

const char* VS =
"attribute vec4 aP, aC, aT; attribute vec3 aN;\n"
"uniform mat4 P, MV, T; uniform mat3 N; uniform vec3 amb, ld[4], lc[4]; uniform vec3 fr;\n"
"varying vec4 c; varying UVP vec4 t; varying float f;\n"
"void main() {\n"
"  vec4 e = MV * aP; gl_Position = P * e; c = aC; t = T * aT;\n"
"#ifdef LIGHT\n"
"  vec3 n = N * aN, l = amb; n /= max(length(n), 0.0001);\n"
"  for (int i = 0; i < 4; i++) l += lc[i] * max(dot(n, ld[i]), 0.0);\n"
"  c.rgb = min(c.rgb * l, 1.0);\n"
"#endif\n"
"  f = (fr.x + e.z) * fr.y;\n"
"}\n";
const char* FS =
"precision mediump float;\n"
"uniform sampler2D tex; uniform vec3 fogc, env; uniform float ref, bias, gam;\n"
"varying vec4 c; varying UVP vec4 t; varying float f;\n"
"void main() {\n"
"  vec4 o = c;\n"
"#ifdef TEX\n"
"#ifdef PROJ\n"
"  vec4 x = texture2DProj(tex, t);\n"
"#else\n"
"  vec4 x = texture2D(tex, t.xy BIAS);\n"
"#endif\n"
"  o.rgb = FUNC;\n"
"  o.a = ALPHA;\n"
"#endif\n"
"#ifdef TEST\n"
"  if (!(o.a TEST ref)) discard;\n"
"#endif\n"
"#ifdef FOG\n"
"  o.rgb = mix(fogc, o.rgb, clamp(f, 0.0, 1.0));\n"
"#endif\n"
"#ifdef GAMMA\n"
"  o.rgb = pow(max(o.rgb, 0.0), vec3(gam));\n"
"#endif\n"
"  gl_FragColor = o;\n"
"}\n";

U shader(U type, const std::string& defs, const char* body) {

    const std::string head = "#ifdef GL_ES\n#ifdef GL_FRAGMENT_PRECISION_HIGH\n#define UVP highp\n#else\n#define UVP mediump\n#endif\n#endif\n" + defs;
    const Str src[2] = { head.c_str(), body };
    U s = CreateShader(type);
    ShaderSource(s, 2, src, 0);
    CompileShader(s);
    int ok = 0;
    GetShaderiv(s, 0x8B81 , &ok);
    if (!ok) { char b[512] = ""; GetShaderInfoLog(s, sizeof b, 0, b); printf("shader: %s\n%s", b, defs.c_str()); }
    return s;
}

const Prog& program(int func, bool texAlpha, bool proj) {

    const bool useGamma = gammaExp != 1 && !added;
    const int test = !alphaTest || alphaFunc == GL_ALWAYS ? 0 : (int)(alphaFunc - GL_NEVER) + 1;
    const unsigned int key = !tex2d ? 0 : 1u + func + (texAlpha ? 8 : 0) + (proj ? 16 : 0) + (bias != 0 ? 32 : 0);
    const unsigned int k = key | (lighting ? 64 : 0) | (fog ? 128 : 0) | (useGamma ? 256 : 0) | test << 9;
    std::map<unsigned int, Prog>::iterator it = progs.find(k);
    if (it != progs.end()) return it->second;

    std::string d;
    if (tex2d) {
        const char* rgb = "x.rgb * c.rgb";
        if (func == Renderer::TEXFUNC_DECAL) rgb = "mix(c.rgb, x.rgb, x.a)";
        if (func == Renderer::TEXFUNC_BLEND) rgb = "mix(c.rgb, env, x.rgb)";
        if (func == Renderer::TEXFUNC_REPLACE) rgb = "x.rgb";
        if (func == Renderer::TEXFUNC_ADD) rgb = "min(x.rgb + c.rgb, 1.0)";
        const char* a = !texAlpha || func == Renderer::TEXFUNC_DECAL ? "c.a" : func == Renderer::TEXFUNC_REPLACE ? "x.a" : "x.a * c.a";
        d += std::string("#define TEX\n#define FUNC ") + rgb + "\n#define ALPHA " + a + "\n";
        d += bias != 0 ? "#define BIAS , bias\n" : "#define BIAS\n";
        if (proj) d += "#define PROJ\n";
    }
    if (lighting) d += "#define LIGHT\n";
    if (fog) d += "#define FOG\n";
    if (useGamma) d += "#define GAMMA\n";
    static const char* const kTest[] = { "", "< -1.0 *", "<", "==", "<=", ">", "!=", ">=" };
    if (test) d += std::string("#define TEST ") + kTest[test] + "\n";

    Prog p;
    p.id = CreateProgram();
    AttachShader(p.id, shader(0x8B31, d, VS));
    AttachShader(p.id, shader(0x8B30, d, FS));
    BindAttribLocation(p.id, A_POS, "aP"); BindAttribLocation(p.id, A_COL, "aC");
    BindAttribLocation(p.id, A_NRM, "aN"); BindAttribLocation(p.id, A_UV, "aT");
    LinkProgram(p.id);
    int ok = 0;
    GetProgramiv(p.id, 0x8B82 , &ok);
    if (!ok) printf("shader: no link\n%s", d.c_str());
#define L(n, s) p.n = GetUniformLocation(p.id, s)
    L(P, "P"); L(MV, "MV"); L(N, "N"); L(T, "T"); L(tex, "tex"); L(ambient, "amb"); L(ld, "ld"); L(lc, "lc");
    L(fog, "fogc"); L(fogRange, "fr"); L(ref, "ref"); L(env, "env"); L(bias, "bias"); L(gamma, "gam");
#undef L
    return progs[k] = p;
}

void draw(GLenum prim, int first, int count) {
    const Prog& p = program(plainEnv ? (int)Renderer::TEXFUNC_MODULATE : s_texFuncNow, plainEnv || s_texAlphaNow, s_projUv);
    if (cur != p.id) { UseProgram(p.id); cur = p.id; }
    UniformMatrix4fv(p.P, 1, 0, mat[0].m);
    UniformMatrix4fv(p.MV, 1, 0, mat[1].m);
    if (p.T >= 0) UniformMatrix4fv(p.T, 1, 0, mat[2].m);
    if (tex2d) { Uniform1i(p.tex, 0); if (p.env >= 0) Uniform3fv(p.env, 1, envCol); if (p.bias >= 0) Uniform1f(p.bias, bias); }
    if (lighting) {
        const float* m = mat[1].m;
        float n[9];
        for (int c = 0; c < 3; c++)
            for (int r = 0; r < 3; r++) {
                const int c1 = (c + 1) % 3, c2 = (c + 2) % 3, r1 = (r + 1) % 3, r2 = (r + 2) % 3;
                n[c * 3 + r] = m[c1 * 4 + r1] * m[c2 * 4 + r2] - m[c2 * 4 + r1] * m[c1 * 4 + r2];
            }
        const float det = m[0] * n[0] + m[1] * n[1] + m[2] * n[2];
        float big = 0;
        for (int i = 0; i < 9; i++) big = fmaxf(big, fabsf(n[i]));
        for (int i = 0; i < 9 && big > 0; i++) n[i] /= det < 0 ? -big : big;
        UniformMatrix3fv(p.N, 1, 0, n);
        float on[12];
        for (int i = 0; i < 12; i++) on[i] = light[i / 3] ? lightCol[i] : 0;
        Uniform3fv(p.ambient, 1, ambient); Uniform3fv(p.ld, 4, lightDir); Uniform3fv(p.lc, 4, on);
    }
    if (fog) {
        const float r[3] = { fogEnd, fogEnd != fogStart ? 1 / (fogEnd - fogStart) : 1, 0 };
        Uniform3fv(p.fogRange, 1, r); Uniform3fv(p.fog, 1, fogCol);
    }
    if (p.ref >= 0) Uniform1f(p.ref, alphaRef);
    if (p.gamma >= 0) Uniform1f(p.gamma, gammaExp);
    DrawArrays(prim, first, count);
}

void start() {
    const char* v = (const char*)::glGetString(GL_VERSION);
    es2 = v && !strstr(v, "ES-CM") && !strstr(v, "ES-CL");
    void* lib = dlopen(es2 ? "libGLESv2.so" : "libGLESv1_CM.so", RTLD_NOW);
#define X(n) *(void**)&n = lib ? dlsym(lib, "gl" #n) : 0; if (!n) n = ::gl##n;
    FX_BOTH(X)
#undef X
#define X(r, n, a) *(void**)&n = lib ? dlsym(lib, "gl" #n) : 0; if (!n) es2 = false;
    if (es2) { FX_ES2(X) }
#undef X
    progs.clear();
    cur = 0;
    for (int i = 0; i < 3; i++) ident(mat[i].m);
    const char* chip = (const char*)::glGetString(GL_RENDERER);
    printf("render: %s, %s, %s\n", v ? v : "?", chip ? chip : "?", es2 ? "own shaders" : "fixed functions");
}

bool cap(GLenum c, bool on) {
    switch (c) {
        case GL_ALPHA_TEST: alphaTest = on; return true;
        case GL_FOG: fog = on; return true;
        case GL_LIGHTING: lighting = on; return true;
        case GL_TEXTURE_2D: tex2d = on; return true;
        case GL_NORMALIZE: case GL_COLOR_MATERIAL: return true;
        default: break;
    }
    if (c >= GL_LIGHT0 && c < GL_LIGHT0 + 4) { light[c - GL_LIGHT0] = on; return true; }
    return false;
}
int slot(GLenum array) { return array == GL_VERTEX_ARRAY ? A_POS : array == GL_COLOR_ARRAY ? A_COL : array == GL_NORMAL_ARRAY ? A_NRM : A_UV; }

void Enable_(GLenum c) { if (!es2 || !cap(c, true)) Enable(c); }
void Disable_(GLenum c) { if (!es2 || !cap(c, false)) Disable(c); }
void DrawArrays_(GLenum p, int f, int n) { if (es2) draw(p, f, n); else DrawArrays(p, f, n); }
void AlphaFunc(GLenum f, float r) { if (es2) { alphaFunc = f; alphaRef = r; } else ::glAlphaFunc(f, r); }
void ShadeModel(GLenum m) { if (!es2) ::glShadeModel(m); }
void MatrixMode(GLenum m) { if (es2) mode = m == GL_PROJECTION ? 0 : m == GL_MODELVIEW ? 1 : 2; else ::glMatrixMode(m); }
void LoadIdentity() { if (es2) ident(mat[mode].m); else ::glLoadIdentity(); }
void LoadMatrixf(const float* m) { if (es2) memcpy(mat[mode].m, m, 64); else ::glLoadMatrixf(m); }
void Scalef(float x, float y, float z) {
    if (!es2) { ::glScalef(x, y, z); return; }
    float* m = mat[mode].m;
    for (int i = 0; i < 4; i++) { m[i] *= x; m[4 + i] *= y; m[8 + i] *= z; }
}
void Translatef(float x, float y, float z) {
    if (!es2) { ::glTranslatef(x, y, z); return; }
    float* m = mat[mode].m;
    for (int i = 0; i < 4; i++) m[12 + i] += m[i] * x + m[4 + i] * y + m[8 + i] * z;
}
void Orthof(float l, float r, float b, float t, float n, float f) {
    if (!es2) { ::glOrthof(l, r, b, t, n, f); return; }
    const float o[16] = { 2 / (r - l), 0, 0, 0, 0, 2 / (t - b), 0, 0, 0, 0, -2 / (f - n), 0,
                          -(r + l) / (r - l), -(t + b) / (t - b), -(f + n) / (f - n), 1 };
    mul(o);
}
void EnableClientState(GLenum a) { if (es2) EnableVertexAttribArray(slot(a)); else ::glEnableClientState(a); }
void DisableClientState(GLenum a) { if (es2) DisableVertexAttribArray(slot(a)); else ::glDisableClientState(a); }
void VertexPointer(int n, GLenum t, int s, const void* p) { if (es2) VertexAttribPointer(A_POS, n, t, 0, s, p); else ::glVertexPointer(n, t, s, p); }
void ColorPointer(int n, GLenum t, int s, const void* p) { if (es2) VertexAttribPointer(A_COL, n, t, 1, s, p); else ::glColorPointer(n, t, s, p); }
void NormalPointer(GLenum t, int s, const void* p) { if (es2) VertexAttribPointer(A_NRM, 3, t, 1, s, p); else ::glNormalPointer(t, s, p); }
void TexCoordPointer(int n, GLenum t, int s, const void* p) { if (es2) VertexAttribPointer(A_UV, n, t, 0, s, p); else ::glTexCoordPointer(n, t, s, p); }
void Color4f(float r, float g, float b, float a) { if (es2) VertexAttrib4f(A_COL, r, g, b, a); else ::glColor4f(r, g, b, a); }
void Fogf(GLenum n, float v) { if (!es2) ::glFogf(n, v); else if (n == GL_FOG_START) fogStart = v; else if (n == GL_FOG_END) fogEnd = v; }
void Fogfv(GLenum n, const float* v) { if (es2) memcpy(fogCol, v, 16); else ::glFogfv(n, v); }
void LightModelfv(GLenum n, const float* v) { if (es2) memcpy(ambient, v, 16); else ::glLightModelfv(n, v); }
void Lightfv(GLenum l, GLenum n, const float* v) {
    if (!es2) { ::glLightfv(l, n, v); return; }
    const int i = (l - GL_LIGHT0) & 3;
    if (n == GL_DIFFUSE) memcpy(lightCol + i * 3, v, 12);
    if (n != GL_POSITION) return;
    const float* m = mat[1].m;
    float d[3], len = 0;
    for (int r = 0; r < 3; r++) { d[r] = m[r] * v[0] + m[4 + r] * v[1] + m[8 + r] * v[2]; len += d[r] * d[r]; }
    len = len > 0 ? 1 / sqrtf(len) : 0;
    for (int r = 0; r < 3; r++) lightDir[i * 3 + r] = d[r] * len;
}
void Materialfv(GLenum f, GLenum n, const float* v) { if (!es2) ::glMaterialfv(f, n, v); }
void Materialf(GLenum f, GLenum n, float v) { if (!es2) ::glMaterialf(f, n, v); }
void TexEnvi(GLenum t, GLenum n, int v) { if (!es2) ::glTexEnvf(t, n, (GLfloat)v);   else if (n == GL_TEXTURE_ENV_MODE) plainEnv = v == GL_MODULATE; }
void TexEnvf(GLenum t, GLenum n, float v) { if (es2) bias = v; else ::glTexEnvf(t, n, v); }
void TexEnvfv(GLenum t, GLenum n, const float* v) { if (es2) memcpy(envCol, v, 16); else ::glTexEnvfv(t, n, v); }
}

#define glBindBuffer fx::BindBuffer
#define glBindTexture fx::BindTexture
#define glBlendFunc fx::BlendFunc
#define glBufferData fx::BufferData
#define glClear fx::Clear
#define glClearColor fx::ClearColor
#define glClearDepthf fx::ClearDepthf
#define glDeleteBuffers fx::DeleteBuffers
#define glDepthFunc fx::DepthFunc
#define glDepthMask fx::DepthMask
#define glDepthRangef fx::DepthRangef
#define glFinish fx::Finish
#define glFrontFace fx::FrontFace
#define glGenBuffers fx::GenBuffers
#define glGenTextures fx::GenTextures
#define glGetString fx::GetString
#define glPixelStorei fx::PixelStorei
#define glReadPixels fx::ReadPixels
#define glScissor fx::Scissor
#define glTexImage2D fx::TexImage2D
#define glTexSubImage2D fx::TexSubImage2D
#define glTexParameteri fx::TexParameteri
#define glViewport fx::Viewport
#define glEnable fx::Enable_
#define glDisable fx::Disable_
#define glDrawArrays fx::DrawArrays_
#define glAlphaFunc fx::AlphaFunc
#define glShadeModel fx::ShadeModel
#define glMatrixMode fx::MatrixMode
#define glLoadIdentity fx::LoadIdentity
#define glLoadMatrixf fx::LoadMatrixf
#define glScalef fx::Scalef
#define glTranslatef fx::Translatef
#define glOrthof fx::Orthof
#define glEnableClientState fx::EnableClientState
#define glDisableClientState fx::DisableClientState
#define glVertexPointer fx::VertexPointer
#define glColorPointer fx::ColorPointer
#define glNormalPointer fx::NormalPointer
#define glTexCoordPointer fx::TexCoordPointer
#define glColor4f fx::Color4f
#define glFogf fx::Fogf
#define glFogfv fx::Fogfv
#define glLightModelfv fx::LightModelfv
#define glLightfv fx::Lightfv
#define glMaterialf fx::Materialf
#define glMaterialfv fx::Materialfv
#define glTexEnvi fx::TexEnvi
#define glTexEnvf fx::TexEnvf
#define glTexEnvfv fx::TexEnvfv
