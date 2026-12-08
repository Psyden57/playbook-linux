/*
 * pvr-gles-atlas — is the SGX540's glTexSubImage2D into a texture ATLAS faithful?
 *
 * Companion to pvr-gles-upload.c.  That one proved a full glTexImage2D at
 * widths 1..8 (tight rows, UNPACK_ALIGNMENT=1) round-trips exactly, so the
 * plain upload path and UNPACK_ALIGNMENT are honoured.  But FemtoVG does not
 * upload whole textures for text: it writes each glyph into a shared LUMINANCE
 * atlas at an arbitrary (x,y) offset with glTexSubImage2D -- and the Cheip
 * shell's artifacts are on small text and icons, i.e. exactly that path.
 *
 * This uploads a small pattern into a 64x64 LUMINANCE atlas at odd offsets and
 * odd widths, renders the atlas through an FBO with a NEAREST quad, reads it
 * back and compares the written rectangle.  A case that comes back garbled
 * names the driver's sub-rectangle handling (typically at x % 4 != 0) as the
 * cause; all clean sends the search back to timing/coordinates.
 *
 * Build: cc-armv7 -O2 -o pvr-gles-atlas pvr-gles-atlas.c -lEGL -lGLESv2
 * Run with MESA_LOADER_DRIVER_OVERRIDE=pvr (surfaceless EGL).
 */
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define ATLAS 64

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
	PFNEGLGETPLATFORMDISPLAYEXTPROC gpd =
		(PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
	if (!gpd) return 1;
	EGLDisplay dpy = gpd(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, NULL);
	EGLint maj, min;
	if (!eglInitialize(dpy, &maj, &min)) return 1;
	eglBindAPI(EGL_OPENGL_ES_API);
	EGLint ca[] = { EGL_SURFACE_TYPE, 0, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
			EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_NONE };
	EGLConfig cfg; EGLint n = 0;
	if (!eglChooseConfig(dpy, ca, &cfg, 1, &n) || !n) return 1;
	EGLint xa[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
	EGLContext ctx = eglCreateContext(dpy, cfg, EGL_NO_CONTEXT, xa);
	if (!ctx || !eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx)) return 1;
	printf("GL_RENDERER: %s\n", glGetString(GL_RENDERER));

	GLuint prog = glCreateProgram();
	glAttachShader(prog, compile(GL_VERTEX_SHADER, VS));
	glAttachShader(prog, compile(GL_FRAGMENT_SHADER, FS));
	glBindAttribLocation(prog, 0, "a_pos");
	glLinkProgram(prog);
	GLint ok = 0; glGetProgramiv(prog, GL_LINK_STATUS, &ok);
	if (!ok) return 2;
	glUseProgram(prog);
	glUniform1i(glGetUniformLocation(prog, "u_tex"), 0);

	/* one RGBA target the size of the atlas, drawn once per case */
	GLuint rt; glGenTextures(1, &rt); glBindTexture(GL_TEXTURE_2D, rt);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, ATLAS, ATLAS, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	GLuint fbo; glGenFramebuffers(1, &fbo);
	glBindFramebuffer(GL_FRAMEBUFFER, fbo);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, rt, 0);
	if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) return 3;
	glViewport(0, 0, ATLAS, ATLAS);
	static const GLfloat quad[] = { -1,-1, 1,-1, -1,1, 1,1 };
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, quad);

	int fails = 0, cases = 0;
	for (int w = 1; w <= 7; w += 2) {          /* odd widths: the tight case */
		for (int ox = 0; ox <= 6; ox += 3) {   /* odd x offsets */
			int oy = 1, h = 3;
			/* fresh zeroed atlas */
			unsigned char zeros[ATLAS * ATLAS];
			memset(zeros, 0, sizeof zeros);
			GLuint tex; glGenTextures(1, &tex); glActiveTexture(GL_TEXTURE0);
			glBindTexture(GL_TEXTURE_2D, tex);
			glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
			glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, ATLAS, ATLAS, 0,
				     GL_LUMINANCE, GL_UNSIGNED_BYTE, zeros);

			unsigned char src[8 * 4];
			for (int y = 0; y < h; y++)
				for (int x = 0; x < w; x++)
					src[y * w + x] = (unsigned char)(90 + y * 50 + x * 5);

			/* the glyph-atlas write */
			glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
			glTexSubImage2D(GL_TEXTURE_2D, 0, ox, oy, w, h,
					GL_LUMINANCE, GL_UNSIGNED_BYTE, src);

			glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
			glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tex);
			glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
			glFinish();

			unsigned char *got = malloc(ATLAS * ATLAS * 4);
			glReadPixels(0, 0, ATLAS, ATLAS, GL_RGBA, GL_UNSIGNED_BYTE, got);

			int bad = 0;
			for (int y = 0; y < h; y++)
				for (int x = 0; x < w; x++) {
					/* glReadPixels row 0 is the framebuffer bottom, and
					 * the quad maps v=0 to it, so readback row r is
					 * texture row r -- no flip. */
					int ry = oy + y;
					int gi = (ry * ATLAS + (ox + x)) * 4;
					if (got[gi] != src[y * w + x]) bad++;
				}
			cases++;
			printf("w=%d x=%d y=%d : %s (%d/%d wrong)\n", w, ox, oy,
			       bad ? "GARBLED" : "ok", bad, w * h);
			if (bad) fails++;
			free(got);
			glDeleteTextures(1, &tex);
		}
	}
	printf("\n%d cases, %d garbled\nRESULT: %s\n", cases, fails,
	       fails ? "SUBTEX UNFAITHFUL" : "sub-rectangle path faithful");
	return fails ? 4 : 0;
}
