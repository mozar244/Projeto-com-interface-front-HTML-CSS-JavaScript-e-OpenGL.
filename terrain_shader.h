#ifndef TERRAIN_SHADER_H
#define TERRAIN_SHADER_H

#include <stdint.h>

/* The Windows GL import library exposes 1.1. Load shader entry points after WGL initializes. */
#define SHADER_FUNCTIONS(X) \
    X(GLuint, glCreateShader, (GLenum)) \
    X(void, glShaderSource, (GLuint, GLsizei, const char *const *, const GLint *)) \
    X(void, glCompileShader, (GLuint)) \
    X(void, glGetShaderiv, (GLuint, GLenum, GLint *)) \
    X(void, glGetShaderInfoLog, (GLuint, GLsizei, GLsizei *, char *)) \
    X(void, glDeleteShader, (GLuint)) \
    X(GLuint, glCreateProgram, (void)) \
    X(void, glAttachShader, (GLuint, GLuint)) \
    X(void, glLinkProgram, (GLuint)) \
    X(void, glGetProgramiv, (GLuint, GLenum, GLint *)) \
    X(void, glGetProgramInfoLog, (GLuint, GLsizei, GLsizei *, char *)) \
    X(void, glUseProgram, (GLuint)) \
    X(void, glDeleteProgram, (GLuint))

#define DECLARE(result, name, args) static result (APIENTRY *p##name) args;
SHADER_FUNCTIONS(DECLARE)
#undef DECLARE

static const char terrain_vertex[] =
    "#version 120\n"
    "varying vec3 tint, normal, position;\n"
    "varying float depth, material;\n"
    "void main() {\n"
    "    vec4 eye = gl_ModelViewMatrix * gl_Vertex;\n"
    "    gl_Position = gl_ProjectionMatrix * eye;\n"
    "    depth = -eye.z;\n"
    "    position = gl_Vertex.xyz;\n"
    "    tint = gl_Color.rgb;\n"
    "    normal = gl_Normal;\n"
    "    material = gl_MultiTexCoord0.x;\n"
    "}\n";

static const char terrain_fragment[] =
    "#version 120\n"
    "varying vec3 tint, normal, position;\n"
    "varying float depth, material;\n"
    "float noise(vec2 p) {\n"
    "    vec3 q = fract(vec3(p.xyx) * 0.1031);\n"
    "    q += dot(q, q.yzx + 33.33);\n"
    "    return fract((q.x + q.y) * q.z);\n"
    "}\n"
    "void main() {\n"
    "    vec3 n = normalize(normal);\n"
    "    vec2 uv = abs(n.y) > 0.5 ? position.xz :\n"
    "              abs(n.x) > 0.5 ? position.zy : position.xy;\n"
    "    vec2 pixel = floor(uv * 16.0);\n"
    "    float footprint = max(fwidth(uv.x), fwidth(uv.y)) * 16.0;\n"
    "    float detail = 1.0 - smoothstep(0.45, 1.6, footprint);\n"
    "    float grain = noise(pixel);\n"
    "    float patch = noise(floor(pixel * 0.25));\n"
    "    float surface = 0.24 * (grain - 0.5) + 0.12 * (patch - 0.5);\n"
    "    vec3 base = tint;\n"
    "    float kind = floor(material + 0.5);\n"
    "    if (kind == 6.0) {\n"
    "        float edge = 0.76 + 0.09 * noise(vec2(pixel.x, floor(uv.y)));\n"
    "        float grass = smoothstep(edge - 0.04, edge + 0.04, fract(uv.y));\n"
    "        base = mix(base, vec3(0.37, 0.53, 0.24), grass);\n"
    "    }\n"
    "    if (kind == 4.0 && abs(n.y) < 0.5)\n"
    "        surface += 0.19 * (noise(vec2(pixel.x, floor(pixel.y * 0.16))) - 0.5);\n"
    "    if (kind == 5.0) surface *= 1.6;\n"
    "    vec3 sun = vec3(0.99, 0.87, 0.67);\n"
    "    vec3 sky = vec3(0.52, 0.64, 0.74);\n"
    "    float diffuse = max(dot(n, normalize(vec3(-0.46, 0.79, -0.40))), 0.0);\n"
    "    vec3 light = sky * (0.68 + 0.18 * n.y) + sun * diffuse * 0.51;\n"
    "    vec3 color = base * (1.0 + detail * surface) * light;\n"
    "    gl_FragColor = vec4(mix(color, vec3(0.65, 0.77, 0.75),\n"
    "                            smoothstep(17.0, 58.0, depth)), 1.0);\n"
    "}\n";

static PROC shader_entry(const char *name)
{
    PROC proc = wglGetProcAddress(name);
    uintptr_t address = (uintptr_t)proc;
    if (address <= 3 || address == UINTPTR_MAX) return NULL;
    return proc;
}

static GLuint compile_shader(GLenum type, const char *source)
{
    GLuint shader = pglCreateShader(type);
    if (!shader) return 0;
    pglShaderSource(shader, 1, &source, NULL);
    pglCompileShader(shader);
    GLint compiled = GL_FALSE;
    pglGetShaderiv(shader, 0x8B81, &compiled); /* GL_COMPILE_STATUS */
    if (compiled) return shader;
    char log[2048] = {0};
    pglGetShaderInfoLog(shader, sizeof log, NULL, log);
    fprintf(stderr, "GLSL: %s\n", log);
    pglDeleteShader(shader);
    return 0;
}

static GLuint make_terrain_program(void)
{
#define LOAD(result, name, args) \
    p##name = (result (APIENTRY *) args)shader_entry(#name); \
    if (!p##name) return 0;
    SHADER_FUNCTIONS(LOAD)
#undef LOAD

    GLuint vertex = compile_shader(0x8B31, terrain_vertex); /* GL_VERTEX_SHADER */
    GLuint fragment = compile_shader(0x8B30, terrain_fragment); /* GL_FRAGMENT_SHADER */
    GLuint program = 0;
    if (vertex && fragment) {
        program = pglCreateProgram();
        if (program) {
            pglAttachShader(program, vertex);
            pglAttachShader(program, fragment);
            pglLinkProgram(program);
            GLint linked = GL_FALSE;
            pglGetProgramiv(program, 0x8B82, &linked); /* GL_LINK_STATUS */
            if (!linked) {
                char log[2048] = {0};
                pglGetProgramInfoLog(program, sizeof log, NULL, log);
                fprintf(stderr, "GLSL: %s\n", log);
                pglDeleteProgram(program);
                program = 0;
            }
        }
    }
    if (vertex) pglDeleteShader(vertex);
    if (fragment) pglDeleteShader(fragment);
    return program;
}

#undef SHADER_FUNCTIONS
#endif
