/*
 * pvr-gles-filter — does the SGX540 sample textures faithfully when FILTERING?
 *
 * Why this test, after the others failed:
 *   pvr-gles-upload/atlas proved the *upload* path and an exact 1:1 NEAREST
 *   readback are faithful.  But both the catacomb desktop and Cheip's shell
 *   damage small glyphs and icons, and both draw text from a texture ATLAS
 *   sampled with filtering at non-integer scale/offset.  That sampling path was
 *   never tested, and it is common to both apps -- so it is the last shared-layer
 *   suspect now that every patched file has been swapped for stock and the
 *   artifact persisted.
 *
 * The test: build a high-contrast Gray8 pattern (a glyph-like ramp next to hard
 * black/white edges), upload it, then render it with GL_LINEAR into a full-size
 * target at several fractional offsets and at 2x magnification, and compare the
 * result against the value computed on the CPU with the same bilinear formula.
 * A driver that rounds or truncates the filter weights, or clamps to nearest,
 * shows up as a systematic error -- and would damage exactly the anti-aliased
 * edges of small text and icon outlines in every GL client at once.
 *
 * Build: cc-armv7 -O2 -o pvr-gles-filter pvr-gles-filter.c -lEGL -lGLESv2
 * Run with MESA_LOADER_DRIVER_OVERRIDE=pvr (surfaceless EGL).
 */
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>

static const char *VS =
    "attribute vec2 a_pos;\n"
    "varying vec2 v_uv;\n"
    "uniform vec2 u_scale;\n"
    "uniform vec2 u_off;\n"
    "void main(){ v_uv = (a_pos*0.5+0.5)*u_scale + u_off;\n"
    "            gl_Position = vec4(a_pos,0.0,1.0); }\n";
static const char *FS =
    "precision highp float;\n"
    "uniform sampler2D u_tex;\n"
    "varying vec2 v_uv;\n"
    "void main(){ gl_FragColor = texture2D(u_tex, v_uv); }\n";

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

#define W 16
#define H 16
static unsigned char src[H][W];

/* CPU bilinear sample of the CLAMP_TO_EDGE texture at (u,v) in [0,1] */
static double bilinear(double u, double v)
{
	double x = u * W - 0.5, y = v * H - 0.5;
	int x0 = (int)floor(x), y0 = (int)floor(y);
	double fx = x - x0, fy = y - y0;
	double acc = 0;
	for (int j = 0; j <= 1; j++)
		for (int i = 0; i <= 1; i++) {
			int xi = x0 + i, yi = y0 + j;
			if (xi < 0) xi = 0; if (xi > W - 1) xi = W - 1;
			if (yi < 0) yi = 0; if (yi > H - 1) yi = H - 1;
			acc += src[yi][xi] * (i ? fx : 1 - fx) * (j ? fy : 1 - fy);
		}
	return acc;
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

	/* a glyph-like pattern: hard edges in the left half, a ramp in the right */
	for (int y = 0; y < H; y++)
		for (int x = 0; x < W; x++)
			src[y][x] = x < W / 2 ? ((x + y) & 1 ? 255 : 0)
					      : (unsigned char)(x * 255 / (W - 1));

	GLuint prog = glCreateProgram();
	glAttachShader(prog, compile(GL_VERTEX_SHADER, VS));
	glAttachShader(prog, compile(GL_FRAGMENT_SHADER, FS));
	glBindAttribLocation(prog, 0, "a_pos");
	glLinkProgram(prog);
	GLint ok = 0; glGetProgramiv(prog, GL_LINK_STATUS, &ok);
	if (!ok) return 2;
	glUseProgram(prog);
	glUniform1i(glGetUniformLocation(prog, "u_tex"), 0);
	GLint u_scale = glGetUniformLocation(prog, "u_scale");
	GLint u_off = glGetUniformLocation(prog, "u_off");

	GLuint tex; glGenTextures(1, &tex); glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, tex);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, W, H, 0,
		     GL_LUMINANCE, GL_UNSIGNED_BYTE, src);

	/* target the same size as the texture */
	GLuint rt; glGenTextures(1, &rt); glBindTexture(GL_TEXTURE_2D, rt);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, W, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	GLuint fbo; glGenFramebuffers(1, &fbo);
	glBindFramebuffer(GL_FRAMEBUFFER, fbo);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, rt, 0);
	if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) return 3;
	glViewport(0, 0, W, H);

	static const GLfloat quad[] = { -1,-1, 1,-1, -1,1, 1,1 };
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, quad);

	/* scales: 1:1 (identity) and 2x.  offsets: whole texels and half texels */
	struct { const char *name; float sx, sy, ox, oy; } cases[] = {
		{ "identity 1:1, no offset",   1.0f, 1.0f, 0.0f, 0.0f },
		{ "1:1, half-texel offset",    1.0f, 1.0f, 0.5f / W, 0.5f / H },
		{ "1:1, quarter-texel offset", 1.0f, 1.0f, 0.25f / W, 0.0f },
		{ "2x magnification, no offset", 0.5f, 0.5f, 0.0f, 0.0f },
		{ "2x, half-texel offset",     0.5f, 0.5f, 0.5f / W, 0.5f / H },
	};
	int fails = 0;
	unsigned char *got = malloc(W * H * 4);
	for (unsigned c = 0; c < sizeof cases / sizeof cases[0]; c++) {
		glUniform2f(u_scale, cases[c].sx, cases[c].sy);
		glUniform2f(u_off, cases[c].ox, cases[c].oy);
		glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
		glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tex);
		glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
		glFinish();
		glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, got);

		double worst = 0, sum = 0; int npx = 0;
		for (int y = 0; y < H; y++)
			for (int x = 0; x < W; x++) {
				double u = ((x + 0.5) / W) * cases[c].sx + cases[c].ox;
				double v = ((y + 0.5) / H) * cases[c].sy + cases[c].oy;
				double want = bilinear(u, v);
				double have = got[(y * W + x) * 4];
				double d = fabs(want - have);
				if (d > worst) worst = d;
				sum += d; npx++;
			}
		double mean = sum / npx;
		/* a faithful bilinear differs only by the driver's interpolation
		 * precision; >6 levels is a real defect, not rounding */
		int bad = worst > 6.0 || mean > 3.0;
		printf("%-30s worst %5.1f  mean %5.2f  %s\n",
		       cases[c].name, worst, mean, bad ? "UNFAITHFUL" : "ok");
		if (bad) fails++;
	}
	free(got);
	printf("\nRESULT: %s\n", fails ? "FILTERING UNFAITHFUL" : "filtering faithful");
	return fails ? 4 : 0;
}
