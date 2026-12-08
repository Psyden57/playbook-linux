/*
 * pvr-gles-bench — how fast is the SGX540 at the thing FemtoVG does?
 *
 * The Cheip shell renders at ~3 fps on this GPU while using ~1% CPU, i.e. it is
 * waiting on the GPU, and it is SLOWER than the software renderer (6 fps at
 * ~95% CPU).  Before blaming the renderer, measure what the hardware can do:
 *
 *   1. fill:  N full-screen textured quads into a 1024x600 FBO (overdraw)
 *   2. many:  N small quads, i.e. one draw call per UI element, which is
 *             FemtoVG's model (a path fill per element, plus AA fringes)
 *   3. kick:  the cost of one draw + glFinish, repeated -- the per-command
 *             round trip to the SGX, which the closed DDK makes synchronous
 *
 * Each is timed with glFinish so the number includes the GPU finish, and repeated
 * to show whether the first (cold, shader compile) frame distorts the result.
 *
 * Build: cc-armv7 -O2 -o pvr-gles-bench pvr-gles-bench.c -lEGL -lGLESv2 -lm
 * Run with MESA_LOADER_DRIVER_OVERRIDE=pvr (surfaceless EGL).
 */
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define W 1024
#define H 600

static const char *VS =
    "attribute vec2 a_pos;\n"
    "attribute vec2 a_off;\n"
    "varying vec2 v_uv;\n"
    "uniform vec2 u_shift;\n"
    "void main(){ v_uv = a_pos*0.5+0.5; gl_Position = vec4(a_pos*0.5 + a_off + u_shift, 0.0, 1.0); }\n";
static const char *FS =
    "precision highp float;\n"
    "uniform sampler2D u_tex;\n"
    "uniform float u_a;\n"
    "varying vec2 v_uv;\n"
    "void main(){ gl_FragColor = texture2D(u_tex, v_uv) * vec4(1.0,1.0,1.0,u_a); }\n";

static GLuint compile(GLenum t, const char *s)
{
	GLuint h = glCreateShader(t);
	glShaderSource(h, 1, &s, NULL);
	glCompileShader(h);
	GLint ok = 0; glGetShaderiv(h, GL_COMPILE_STATUS, &ok);
	if (!ok) { char l[512]; glGetShaderInfoLog(h, sizeof l, NULL, l);
		fprintf(stderr, "shader: %s\n", l); exit(2); }
	return h;
}

static double now_ms(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
}

int main(void)
{
	PFNEGLGETPLATFORMDISPLAYEXTPROC gpd =
		(PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
	if (!gpd) return 1;
	EGLDisplay dpy = gpd(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, NULL);
	EGLint maj, min;
	if (!eglInitialize(dpy, &maj, &min)) return 1;
	eglBindAPI(EGL_OPENGL_ES_API);
	EGLint ca[] = { EGL_SURFACE_TYPE, 0, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
			EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8,
			EGL_DEPTH_SIZE, 24, EGL_STENCIL_SIZE, 8, EGL_NONE };
	EGLConfig cfg; EGLint n = 0;
	if (!eglChooseConfig(dpy, ca, &cfg, 1, &n) || !n) {
		EGLint ca2[] = { EGL_SURFACE_TYPE, 0, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_NONE };
		if (!eglChooseConfig(dpy, ca2, &cfg, 1, &n) || !n) return 1;
	}
	EGLint xa[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
	EGLContext ctx = eglCreateContext(dpy, cfg, EGL_NO_CONTEXT, xa);
	if (!ctx || !eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx)) return 1;
	printf("GL_RENDERER: %s\n%s\n\n", glGetString(GL_RENDERER), glGetString(GL_VERSION));

	GLuint prog = glCreateProgram();
	glAttachShader(prog, compile(GL_VERTEX_SHADER, VS));
	glAttachShader(prog, compile(GL_FRAGMENT_SHADER, FS));
	glBindAttribLocation(prog, 0, "a_pos");
	glBindAttribLocation(prog, 1, "a_off");
	glLinkProgram(prog);
	GLint ok = 0; glGetProgramiv(prog, GL_LINK_STATUS, &ok);
	if (!ok) { char l[512]; glGetProgramInfoLog(prog, sizeof l, NULL, l); fprintf(stderr, "link %s\n", l); return 2; }
	glUseProgram(prog);
	glUniform1i(glGetUniformLocation(prog, "u_tex"), 0);
	GLint u_shift = glGetUniformLocation(prog, "u_shift");
	GLint u_a = glGetUniformLocation(prog, "u_a");

	/* a 256x256 RGBA texture to sample */
	static unsigned char tex_data[256 * 256 * 4];
	for (int i = 0; i < 256 * 256; i++) {
		tex_data[i * 4 + 0] = (unsigned char)(i * 7);
		tex_data[i * 4 + 1] = (unsigned char)(i * 13);
		tex_data[i * 4 + 2] = (unsigned char)(i * 29);
		tex_data[i * 4 + 3] = 255;
	}
	GLuint tex; glGenTextures(1, &tex); glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, tex);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 256, 256, 0, GL_RGBA, GL_UNSIGNED_BYTE, tex_data);

	/* the target: what the scanout is */
	GLuint rt; glGenTextures(1, &rt); glBindTexture(GL_TEXTURE_2D, rt);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, W, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	GLuint fbo; glGenFramebuffers(1, &fbo);
	glBindFramebuffer(GL_FRAMEBUFFER, fbo);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, rt, 0);
	if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
		printf("FBO incomplete\n"); return 3; }
	glViewport(0, 0, W, H);

	glEnableVertexAttribArray(0);
	glEnableVertexAttribArray(1);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	static const GLfloat quad[] = { -1,-1, 1,-1, -1,1, 1,1 };

	/* ---- 1. full-screen overdraw ---- */
	for (int pass = 0; pass < 2; pass++) {          /* pass 1 cold, pass 2 warm */
		glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 0, (GLfloat[]){0,0});
		glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, quad);
		double t0 = now_ms();
		for (int i = 0; i < 20; i++) {
			glUniform1f(u_a, 0.05f);
			glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
		}
		glFinish();
		double dt = now_ms() - t0;
		if (pass)
			printf("fill  : 20 full-screen layered quads (%.1f Mpix of blending): %7.1f ms  -> %5.1f fps-equivalent\n",
			       20.0 * W * H / 1e6, dt, 20000.0 / dt);
	}

	/* ---- 2. many small quads (FemtoVG's model) ----
	 * Two variants, because the FIRST attempt at this was confounded: a
	 * client-side vertex array (glVertexAttribPointer with a CPU pointer, no
	 * VBO) makes the driver copy per draw, which is not what femtovg does.
	 * femtovg uploads ONE vertex buffer per frame and issues a draw call per
	 * command against it.  So measure both, and compare with the batched case
	 * below: the only difference between "many VBO" and "batch" is the number
	 * of draw calls over the SAME data. */
	{
		const int N = 400;
		const int V = N * 4;
		GLfloat *pos = malloc(sizeof(GLfloat) * 2 * V);
		GLfloat *offv = malloc(sizeof(GLfloat) * 2 * V);
		for (int i = 0; i < N; i++) {
			float ox = ((i % 20) - 10) * 0.09f;
			float oy = ((i / 20) - 10) * 0.09f;
			const GLfloat q[4][2] = {{-1,-1},{1,-1},{-1,1},{1,1}};
			for (int v = 0; v < 4; v++) {
				pos[(i*4+v)*2+0] = q[v][0] * 0.09f;
				pos[(i*4+v)*2+1] = q[v][1] * 0.09f;
				offv[(i*4+v)*2+0] = ox;
				offv[(i*4+v)*2+1] = oy;
			}
		}
		GLuint vbo_pos, vbo_off;
		glGenBuffers(1, &vbo_pos); glGenBuffers(1, &vbo_off);
		glBindBuffer(GL_ARRAY_BUFFER, vbo_pos);
		glBufferData(GL_ARRAY_BUFFER, sizeof(GLfloat)*2*V, pos, GL_STATIC_DRAW);
		glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, 0);
		glBindBuffer(GL_ARRAY_BUFFER, vbo_off);
		glBufferData(GL_ARRAY_BUFFER, sizeof(GLfloat)*2*V, offv, GL_STATIC_DRAW);
		glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 0, 0);
		glUniform2f(u_shift, 0, 0);
		glUniform1f(u_a, 0.5f);

		/* (a) N draw calls over a bound VBO -- femtovg's shape */
		double t0 = now_ms();
		for (int i = 0; i < N; i++)
			glDrawArrays(GL_TRIANGLE_STRIP, i * 4, 4);
		glFinish();
		double dt_vbo = now_ms() - t0;
		printf("many  : %d draw calls over a bound VBO (femtovg's shape):        %7.1f ms  (%5.3f ms/draw)\n",
		       N, dt_vbo, dt_vbo / N);

		/* (b) the same N quads as 4 vertices each but ONE draw call: an
		 * indexed draw over the same buffer.  The ONLY difference from (a)
		 * is the number of draw calls. */
		{
			GLushort *idx = malloc(sizeof(GLushort) * 6 * N);
			for (int i = 0; i < N; i++) {
				idx[i*6+0] = i*4+0; idx[i*6+1] = i*4+1; idx[i*6+2] = i*4+2;
				idx[i*6+3] = i*4+1; idx[i*6+4] = i*4+3; idx[i*6+5] = i*4+2;
			}
			GLuint ibo; glGenBuffers(1, &ibo);
			glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo);
			glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(GLushort)*6*N, idx, GL_STATIC_DRAW);
			t0 = now_ms();
			glDrawElements(GL_TRIANGLES, 6 * N, GL_UNSIGNED_SHORT, 0);
			glFinish();
			double dt = now_ms() - t0;
			printf("batch : the same %d quads in ONE indexed draw call:              %7.1f ms\n", N, dt);
			printf("        => per-draw-call overhead is about %5.3f ms\n", (dt_vbo - dt) / N);
			free(idx);
		}
		free(pos); free(offv);
	}

	/* ---- 3. the per-command round trip: one draw + finish ---- */
	{
		const int N = 50;
		double t0 = now_ms();
		for (int i = 0; i < N; i++) {
			glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
			glFinish();
		}
		double dt = now_ms() - t0;
		printf("kick  : %d draw+glFinish round trips:                            %7.1f ms  (%5.2f ms/kick)\n",
		       N, dt, dt / N);
	}
	return 0;
}
