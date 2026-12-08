/*
 * pvr-gles-upload — is the SGX540's GLES2 texture upload faithful?
 *
 * The Cheip shell's GL renderer (FemtoVG) shows wrong pixels on small text,
 * icons and the clock: content it uploads into a texture atlas and samples the
 * same frame.  Two consumer-side causes are already ruled out by reading
 * femtovg 0.28 — UNPACK_ROW_LENGTH is guarded on `OpenGL ES 2.` (the SGX
 * matches) and its uploads are tightly packed (take_upload() copies rows) — so
 * the remaining question is whether the driver's own upload path is faithful.
 *
 * This uploads a Gray8 (GL_LUMINANCE) image at widths 1..8, tight rows,
 * UNPACK_ALIGNMENT=1 exactly as femtovg does, renders it through an FBO with a
 * NEAREST-sampled fullscreen quad, reads it back and compares.  A width that
 * comes back garbled (typically w % 4 != 0) means the driver ignores
 * UNPACK_ALIGNMENT and the fix belongs in the consumer (pad rows to 4) or the
 * DDK.  All clean means the upload path is fine and the artifacts come from
 * timing (tile-based deferred read-after-write), not from the upload.
 *
 * Build (host, armv7 musl sysroot; see rootfs/cheip/build-shell.sh):
 *   cc-armv7 -O2 -o pvr-gles-upload pvr-gles-upload.c -lEGL -lGLESv2
 * Run on the unit with MESA_LOADER_DRIVER_OVERRIDE=pvr (surfaceless EGL).
 */
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static const char *VS =
    "attribute vec2 a_pos;\n"
    "varying vec2 v_uv;\n"
    "void main(){ v_uv = a_pos*0.5+0.5; gl_Position = vec4(a_pos,0.0,1.0); }\n";
static const char *FS =
    "precision mediump float;\n"
    "uniform sampler2D u_tex;\n"
    "varying vec2 v_uv;\n"
    "void main(){ gl_FragColor = texture2D(u_tex, v_uv); }\n";

static GLuint compile(GLenum type, const char *src)
{
	GLuint s = glCreateShader(type);
	glShaderSource(s, 1, &src, NULL);
	glCompileShader(s);
	GLint ok = 0; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
	if (!ok) { char log[512]; glGetShaderInfoLog(s, sizeof log, NULL, log);
		fprintf(stderr, "shader: %s\n", log); exit(2); }
	return s;
}

int main(void)
{
	PFNEGLGETPLATFORMDISPLAYEXTPROC get_platform_display =
		(PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
	if (!get_platform_display) { fprintf(stderr, "no eglGetPlatformDisplayEXT\n"); return 1; }
	EGLDisplay dpy = get_platform_display(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, NULL);
	EGLint maj, min;
	if (!eglInitialize(dpy, &maj, &min)) { fprintf(stderr, "eglInitialize failed\n"); return 1; }
	eglBindAPI(EGL_OPENGL_ES_API);
	EGLint cfg_attr[] = { EGL_SURFACE_TYPE, 0, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
			      EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_NONE };
	EGLConfig cfg; EGLint n = 0;
	if (!eglChooseConfig(dpy, cfg_attr, &cfg, 1, &n) || !n) {
		fprintf(stderr, "no config\n"); return 1; }
	EGLint ctx_attr[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
	EGLContext ctx = eglCreateContext(dpy, cfg, EGL_NO_CONTEXT, ctx_attr);
	if (!ctx || !eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx)) {
		fprintf(stderr, "context failed\n"); return 1; }
	printf("GL_VERSION:  %s\n", glGetString(GL_VERSION));
	printf("GL_RENDERER: %s\n", glGetString(GL_RENDERER));
	printf("GL_VENDOR:   %s\n\n", glGetString(GL_VENDOR));

	GLuint prog = glCreateProgram();
	glAttachShader(prog, compile(GL_VERTEX_SHADER, VS));
	glAttachShader(prog, compile(GL_FRAGMENT_SHADER, FS));
	glBindAttribLocation(prog, 0, "a_pos");
	glLinkProgram(prog);
	GLint ok = 0; glGetProgramiv(prog, GL_LINK_STATUS, &ok);
	if (!ok) { char log[512]; glGetProgramInfoLog(prog, sizeof log, NULL, log);
		fprintf(stderr, "link: %s\n", log); return 2; }
	glUseProgram(prog);
	glUniform1i(glGetUniformLocation(prog, "u_tex"), 0);

	int fails = 0;
	const int H = 3;
	for (int w = 1; w <= 8; w++) {
		unsigned char src[16 * 3];
		for (int y = 0; y < H; y++)
			for (int x = 0; x < w; x++)
				src[y * w + x] = (unsigned char)(40 + y * 60 + x * 7);

		/* source texture: Gray8, tight rows, the alignment femtovg sets */
		GLuint tex; glGenTextures(1, &tex); glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, tex);
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, w, H, 0,
			     GL_LUMINANCE, GL_UNSIGNED_BYTE, src);

		/* colour target */
		GLuint rt; glGenTextures(1, &rt); glBindTexture(GL_TEXTURE_2D, rt);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		GLuint fbo; glGenFramebuffers(1, &fbo);
		glBindFramebuffer(GL_FRAMEBUFFER, fbo);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, rt, 0);
		if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
			fprintf(stderr, "FBO incomplete at w=%d\n", w); return 3; }
		glViewport(0, 0, w, H);
		glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);

		static const GLfloat quad[] = { -1,-1, 1,-1, -1,1, 1,1 };
		glEnableVertexAttribArray(0);
		glBindBuffer(GL_ARRAY_BUFFER, 0);
		glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, quad);
		glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tex);
		glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
		glFinish();

		unsigned char got[16 * 3 * 4];
		glReadPixels(0, 0, w, H, GL_RGBA, GL_UNSIGNED_BYTE, got);

		int bad = 0;
		for (int y = 0; y < H; y++)
			for (int x = 0; x < w; x++) {
				int i = (y * w + x) * 4;
				if (got[i] != src[y * w + x]) {
					if (bad < 3)
						printf("  w=%d (%d,%d): want %3d got %3d\n",
						       w, x, y, src[y * w + x], got[i]);
					bad++;
				}
			}
		printf("w=%2d : %s (%d/%d wrong)\n", w, bad ? "GARBLED" : "ok", bad, w * H);
		if (bad) fails++;

		glBindFramebuffer(GL_FRAMEBUFFER, 0);
		glDeleteFramebuffers(1, &fbo);
		glDeleteTextures(1, &rt);
		glDeleteTextures(1, &tex);
	}
	printf("\nRESULT: %s\n", fails ? "DRIVER UPLOAD UNFAITHFUL" : "upload path faithful");
	return fails ? 4 : 0;
}
