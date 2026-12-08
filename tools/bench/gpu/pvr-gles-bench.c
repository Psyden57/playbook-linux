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
    "uniform vec4 u_block[16];\n"
    "void main(){ v_uv = a_pos*0.5+0.5; gl_Position = vec4(a_pos*0.5 + a_off + u_shift + u_block[0].xy*0.0, 0.0, 1.0); }\n";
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

/* A real GPU barrier on this DDK.
 *
 * MEASURED (session 95): glFinish() alone returns immediately for FBO work on
 * this driver -- 20 full-screen quads (12.3 Mpix, ~5 ms of fill when issued as
 * 20 separate draws) timed 0.0 ms when issued as ONE indexed draw and finished
 * with glFinish.  0 ms for 12.3 Mpix of blending is not possible, so glFinish
 * is not waiting on the render.  A glReadPixels of drawn pixels IS: it must
 * return correct contents, so the driver completes the render first.
 *
 * Use this for any timing whose result is meant to include GPU work.  A
 * glFinish-only timing is a LOWER BOUND and can understate by orders of
 * magnitude on the batched paths -- which are exactly the paths a batching
 * renderer would use, so the error is in the direction that would wrongly
 * bless a Skia build.
 */
static void gpu_sync(void)
{
	static unsigned char px[4];
	glFinish();
	glReadPixels(512, 300, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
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

	/* Calibrate the barrier: gpu_sync() ends with a glReadPixels, which on this
	 * DDK costs real time by itself.  Measure it on a settled FBO so every arm
	 * below can be reported NET of it. */
	double sync_overhead;
	{
		double s0 = now_ms();
		gpu_sync();
		sync_overhead = now_ms() - s0;
		printf("sync  : one gpu_sync() barrier on a settled FBO:                  %7.2f ms  (overhead to subtract)\n\n",
		       sync_overhead);
	}

	/* ---- 1. full-screen overdraw ---- */
	for (int pass = 0; pass < 2; pass++) {          /* pass 1 cold, pass 2 warm */
		glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 0, (GLfloat[]){0,0});
		glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, quad);
		double t0 = now_ms();
		for (int i = 0; i < 20; i++) {
			glUniform1f(u_a, 0.05f);
			glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
		}
		gpu_sync();
		double dt = now_ms() - t0 - sync_overhead;
		if (dt < 0) dt = 0;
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
		gpu_sync();
		double dt_vbo = now_ms() - t0 - sync_overhead;
		if (dt_vbo < 0) dt_vbo = 0;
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
			gpu_sync();
			double dt = now_ms() - t0 - sync_overhead;
			if (dt < 0) dt = 0;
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
			gpu_sync();
		}
		double dt = now_ms() - t0 - N * sync_overhead;
		if (dt < 0) dt = 0;
		printf("kick  : %d draw+barrier round trips:                             %7.1f ms  (%5.2f ms/kick)\n",
		       N, dt, dt / N);
	}

	/* ---- 4. THE SESSION-95 EXPERIMENT: is a batching renderer enough? ----
	 *
	 * Arms 2 already showed 400 draws over one VBO cost ~0.16 ms each while the
	 * same geometry in one indexed draw is ~0.1 ms.  That is necessary but not
	 * sufficient to justify a Skia build, because Skia still changes state and
	 * uploads uniforms per batch.  So time a sequence that replicates
	 * femtovg 0.28's REAL per-antialiased-path shape, and a realistic batched
	 * shape, over the SAME VBO and the SAME 400 quads:
	 *
	 *   arm A (femtovg's concave_fill, renderer/opengl.rs:552): for each path,
	 *     glEnable(STENCIL_TEST), stencil_mask/stencil_func, color_mask(0,0,0,0),
	 *     set_uniforms (ONE glUniform4fv of 16 vec4 = 64 floats) + 3 texture
	 *     binds, stencil_op_separate x2, draw the fan; then color_mask(1,1,1,1),
	 *     set_uniforms AGAIN, stencil_func, stencil_op, draw fringes, then
	 *     stencil_func NOTEQUAL, stencil_op ZERO, draw the cover; then
	 *     stencil_mask, glDisable(STENCIL_TEST).  i.e. 2 uniform uploads and
	 *     ~12 state changes for EVERY antialiased path, 2-3 draw calls.
	 *     (This is what the brief calls "two plus 2x16 uniform uploads".)
	 *
	 *   arm B (batched): the same 400 quads, the same uniforms uploaded ONCE,
	 *     the state set ONCE, in a single indexed draw -- what Ganesh would do
	 *     with 400 same-paint rects.
	 *
	 * Read it as: if B is fast and A is ~A, batching fixes it and Skia is worth
	 * building; if B is ALSO ~0.16 ms/draw the wall is per-kick and no renderer
	 * helps (HANDOFF 4a's gate).
	 */
	{
		const int N = 400;
		const int V = N * 4;
		GLfloat *pos = malloc(sizeof(GLfloat) * 2 * V);
		GLfloat *offv = malloc(sizeof(GLfloat) * 2 * V);
		GLushort *idx = malloc(sizeof(GLushort) * 6 * N);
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
			idx[i*6+0] = i*4+0; idx[i*6+1] = i*4+1; idx[i*6+2] = i*4+3;
			idx[i*6+3] = i*4+1; idx[i*6+4] = i*4+2; idx[i*6+5] = i*4+3;
		}
		GLuint vbo_pos, vbo_off, ibo;
		glGenBuffers(1, &vbo_pos); glGenBuffers(1, &vbo_off); glGenBuffers(1, &ibo);
		glBindBuffer(GL_ARRAY_BUFFER, vbo_pos);
		glBufferData(GL_ARRAY_BUFFER, sizeof(GLfloat)*2*V, pos, GL_STATIC_DRAW);
		glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, 0);
		glBindBuffer(GL_ARRAY_BUFFER, vbo_off);
		glBufferData(GL_ARRAY_BUFFER, sizeof(GLfloat)*2*V, offv, GL_STATIC_DRAW);
		glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 0, 0);
		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo);
		glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(GLushort)*6*N, idx, GL_STATIC_DRAW);

		/* femtovg's uniform block: 16 vec4 = 64 floats, uploaded with ONE
		 * glUniform4fv per set_uniforms() call (program.rs set_config). */
		static GLfloat uniforms[16 * 4];
		for (int i = 0; i < 16 * 4; i++) uniforms[i] = 0.001f * (i % 7);
		GLint u_block = glGetUniformLocation(prog, "u_block[0]");
		if (u_block < 0)
			printf("WARNING: u_block not found -- the uniform-upload arm would be blind\n");
		else
			glUniform4fv(u_block, 16, uniforms);   /* warm it once */

		/* Repeat each arm R times PER BARRIER.  One gpu_sync() costs ~33 ms on
		 * this DDK, so a single-shot arm is mostly barrier; R repetitions make
		 * it ~R*work + one barrier and the barrier's share falls below 1%. */
		const int R = 8;

		/* ---- arm A: femtovg's concave_fill, per antialiased path ---- */
		double tA;
		{
			double t0 = now_ms();
			for (int rep = 0; rep < R; rep++)
			for (int i = 0; i < N; i++) {
				/* stencil pass */
				glEnable(GL_STENCIL_TEST);
				glStencilMask(0xff);
				glStencilFunc(GL_ALWAYS, 0, 0xff);
				glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
				glUniform4fv(u_block, 16, uniforms);           /* set_uniforms #1 */
				glUniform1f(u_a, 1.0f);
				glActiveTexture(GL_TEXTURE0);   glBindTexture(GL_TEXTURE_2D, tex);
				glActiveTexture(GL_TEXTURE1);   glBindTexture(GL_TEXTURE_2D, tex);
				glActiveTexture(GL_TEXTURE2);   glBindTexture(GL_TEXTURE_2D, tex);
				glStencilOpSeparate(GL_FRONT, GL_KEEP, GL_KEEP, GL_INCR_WRAP);
				glStencilOpSeparate(GL_BACK,  GL_KEEP, GL_KEEP, GL_DECR_WRAP);
				glDisable(GL_CULL_FACE);
				glDrawArrays(GL_TRIANGLE_STRIP, i * 4, 4);    /* the fan */
				glEnable(GL_CULL_FACE);
				/* fill pass */
				glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
				glUniform4fv(u_block, 16, uniforms);           /* set_uniforms #2 */
				glUniform1f(u_a, 0.5f);
				glStencilFunc(GL_EQUAL, 0x0, 0xff);
				glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
				glDrawArrays(GL_TRIANGLE_STRIP, i * 4, 4);    /* the fringes */
				/* cover pass */
				glStencilFunc(GL_NOTEQUAL, 0x0, 0xff);
				glStencilOp(GL_ZERO, GL_ZERO, GL_ZERO);
				glDrawArrays(GL_TRIANGLE_STRIP, i * 4, 4);    /* the cover */
				glStencilMask(0xff);
				glDisable(GL_STENCIL_TEST);
			}
			gpu_sync();
			tA = now_ms() - t0 - sync_overhead;
			if (tA < 0) tA = 0;
			printf("femtovg: %d antialiased paths x%d, its REAL per-path sequence: %7.1f ms  (%5.3f ms/path, %5.1f ms/frame)\n",
			       N, R, tA, tA / (R * N), tA / R);
		}

		/* ---- arm B: the same geometry, batched the way Ganesh would ---- */
		double tB;
		{
			double t0 = now_ms();
			for (int rep = 0; rep < R; rep++) {
			glEnable(GL_STENCIL_TEST);
			glStencilMask(0xff);
			glStencilFunc(GL_ALWAYS, 0, 0xff);
			glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
			glUniform4fv(u_block, 16, uniforms);               /* ONE upload */
			glUniform1f(u_a, 0.5f);
			glActiveTexture(GL_TEXTURE0);   glBindTexture(GL_TEXTURE_2D, tex);
			glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
			glDrawElements(GL_TRIANGLES, 6 * N, GL_UNSIGNED_SHORT, 0);  /* ONE draw */
			glDisable(GL_STENCIL_TEST);
			}
			gpu_sync();
			tB = now_ms() - t0 - sync_overhead;
			if (tB < 0) tB = 0;
			printf("batched: the same %d quads, ONE state set + ONE draw, x%d:   %7.1f ms  (%5.3f ms/frame)\n",
			       N, R, tB, tB / R);
		}

		printf("        => femtovg's sequence costs %5.2fx the batched one\n",
		       tB > 0 ? tA / tB : 0.0);
		printf("        => GATE: if 'batched' is ALSO ~%.3f ms/draw the wall is\n"
		       "           per-kick and no renderer change fixes it (keep software).\n",
		       tB / N);

		/* ---- THE CONTROL (trap 484): is the batched arm actually rasterizing?
		 * An arm reporting less time than the fill rate physically permits is
		 * measuring an elision, not a draw.  The fill arm rasterizes 20
		 * full-screen quads = 12.3 Mpix in ~5 ms, so we know what that work
		 * costs.  Do the EXACT SAME work in ONE indexed draw:
		 *   - C ~= 5 ms  -> rasterization is real and the batched arms hold;
		 *   - C << 5 ms  -> the driver drops the geometry and every "batched"
		 *                   number here (arm B included) is invalid.
		 * A pixel readback proves the FBO was genuinely written. */
		{
			const int M = 20, MV = M * 4;
			GLfloat *fp = malloc(sizeof(GLfloat) * 2 * MV);
			GLfloat *fo = malloc(sizeof(GLfloat) * 2 * MV);
			GLushort *fi = malloc(sizeof(GLushort) * 6 * M);
			for (int i = 0; i < M; i++) {
				const GLfloat q[4][2] = {{-1,-1},{1,-1},{-1,1},{1,1}};
				for (int v = 0; v < 4; v++) {
					fp[(i*4+v)*2+0] = q[v][0]; fp[(i*4+v)*2+1] = q[v][1];
					fo[(i*4+v)*2+0] = 0;       fo[(i*4+v)*2+1] = 0;
				}
				fi[i*6+0] = i*4+0; fi[i*6+1] = i*4+1; fi[i*6+2] = i*4+3;
				fi[i*6+3] = i*4+1; fi[i*6+4] = i*4+2; fi[i*6+5] = i*4+3;
			}
			GLuint fv, fo2, fib;
			glGenBuffers(1, &fv); glGenBuffers(1, &fo2); glGenBuffers(1, &fib);
			glBindBuffer(GL_ARRAY_BUFFER, fv);
			glBufferData(GL_ARRAY_BUFFER, sizeof(GLfloat)*2*MV, fp, GL_STATIC_DRAW);
			glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, 0);
			glBindBuffer(GL_ARRAY_BUFFER, fo2);
			glBufferData(GL_ARRAY_BUFFER, sizeof(GLfloat)*2*MV, fo, GL_STATIC_DRAW);
			glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 0, 0);
			glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, fib);
			glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(GLushort)*6*M, fi, GL_STATIC_DRAW);
			glUniform2f(u_shift, 0, 0);
			glUniform1f(u_a, 0.05f);
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			glDisable(GL_STENCIL_TEST);

			double c0 = now_ms();
			glDrawElements(GL_TRIANGLES, 6 * M, GL_UNSIGNED_SHORT, 0);
			gpu_sync();
			double tC_glfinish = now_ms() - c0;

			/* glFinish alone proved insufficient here (see below), so time the
			 * readback too: a full 1024x600 readback CANNOT complete before the
			 * rasterization has, so it is the real barrier. */
			double c1 = now_ms();
			unsigned char px[4] = {0,0,0,0};
			glReadPixels(512, 300, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
			double tC_sync = now_ms() - c0;
			double tRb = now_ms() - c1;

			printf("control: the SAME 12.3 Mpix of fill, ONE indexed draw:\n");
			printf("         draw+glFinish      = %7.2f ms\n", tC_glfinish);
			printf("         draw+readback(sync)= %7.2f ms   (readback itself %.2f ms)\n",
			       tC_sync, tRb);
			printf("         (the fill arm, 20 SEPARATE draws of the same pixels, is ~5 ms)\n");
			printf("         readback pixel = %02x %02x %02x %02x (non-zero = the FBO drew)\n",
			       px[0], px[1], px[2], px[3]);
			if (tC_glfinish < 1.0 && tC_sync > 2.0)
				printf("         !! glFinish returned in %.2f ms for work that takes %.1f ms --\n"
				       "            the DDK does NOT sync the FBO on glFinish.  Every batched\n"
				       "            timing above used glFinish, so treat it as a LOWER BOUND and\n"
				       "            re-measure the arms with a readback barrier.\n",
				       tC_glfinish, tC_sync);
			free(fp); free(fo); free(fi);
		}

		free(pos); free(offv); free(idx);
	}
	return 0;
}
