// SPDX-License-Identifier: MIT
/*
 * Show a still picture of random noise through KMS and count the VOP2
 * interrupts, first with an idle memory bus and then with CPU threads copying
 * memory. The picture is either AFBC (16x16, YTR, sparse) or linear. Nothing
 * is redrawn and there are no page flips while it counts.
 *
 * The program waits for every vblank, so VOP2 raises one interrupt per frame.
 * Everything on top of that is POST_BUF_EMPTY. This counts interrupts, not lost
 * data: events that arrive before the handler has cleared the status count
 * once, so the real number can be higher. The kernel log is rate limited and
 * shows only a few of them.
 *
 * For RK3588 with a single display connected: all its video ports share one
 * interrupt line.
 *
 * Build: gcc -O2 -pthread vop2-afbc-underrun.c -o vop2-afbc-underrun \
 *            $(pkg-config --cflags --libs libdrm gbm egl glesv2)
 * Run as root on a console where no compositor holds the display:
 *        vop2-afbc-underrun [-l] [-m 3840x2160@120] [-t 4] [-s 3]
 *        -l  linear buffer instead of AFBC
 * If it is interrupted while a compositor has the card open on another console,
 * switch console to get the picture back.
 */
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#include <GLES2/gl2ext.h>
#include <drm_fourcc.h>
#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <gbm.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <xf86drm.h>
#include <xf86drmMode.h>

#define COPY_SIZE	(64UL << 20)
#define MAX_THREADS	8

static atomic_bool stop;

static double now(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec + t.tv_nsec * 1e-9;
}

/* Sum of the per-CPU counters on the "vop" line of /proc/interrupts */
static unsigned long vop_interrupts(void)
{
	unsigned long sum = 0;
	char line[1024], *p, *end;
	int found = 0;
	FILE *f = fopen("/proc/interrupts", "r");

	if (!f)
		err(1, "/proc/interrupts");
	while (!found && fgets(line, sizeof(line), f)) {
		if (!strstr(line, ".vop"))
			continue;
		found = 1;
		p = strchr(line, ':') + 1;
		for (;;) {
			unsigned long v = strtoul(p, &end, 10);

			if (end == p)
				break;
			sum += v;
			p = end;
		}
	}
	fclose(f);
	if (!found)
		errx(1, "no vop line in /proc/interrupts");
	return sum;
}

static void *copy_memory(void *arg)
{
	char *src = malloc(COPY_SIZE), *dst = malloc(COPY_SIZE);
	double *rate = arg, start;
	unsigned long n = 0;

	if (!src || !dst)
		errx(1, "out of memory");
	memset(src, 1, COPY_SIZE);
	memset(dst, 2, COPY_SIZE);
	start = now();
	while (!stop) {
		memcpy(dst, src, COPY_SIZE);
		/* keep the compiler from dropping the copy */
		__asm__ volatile("" : : "r"(dst) : "memory");
		n++;
	}
	*rate = n * COPY_SIZE / (now() - start) / 1e9;
	free(src);
	free(dst);
	return NULL;
}

static int open_drm(const char *driver, const char *node, int first)
{
	char path[64];

	for (int i = first; i < first + 8; i++) {
		drmVersionPtr v;
		int fd, match;

		snprintf(path, sizeof(path), "/dev/dri/%s%d", node, i);
		fd = open(path, O_RDWR | O_CLOEXEC);
		if (fd < 0)
			continue;
		v = drmGetVersion(fd);
		match = v && !strcmp(v->name, driver);
		drmFreeVersion(v);
		if (match)
			return fd;
		close(fd);
	}
	errx(1, "no %s device", driver);
}

static GLuint shader(GLenum type, const char *src)
{
	GLuint s = glCreateShader(type);
	GLint ok;

	glShaderSource(s, 1, &src, NULL);
	glCompileShader(s);
	glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
	if (!ok)
		errx(1, "shader does not compile");
	return s;
}

static void draw_noise(struct gbm_device *gbm, struct gbm_bo *bo, int w, int h)
{
	static const char vs[] =
		"#version 300 es\n"
		"void main() {\n"
		"  vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));\n"
		"  gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);\n"
		"}\n";
	static const char fs[] =
		"#version 300 es\n"
		"precision highp float; precision highp int;\n"
		"out vec4 color;\n"
		"void main() {\n"
		"  uvec2 q = uvec2(gl_FragCoord.xy);\n"
		"  uint h = (q.x * 1973u + q.y * 9277u + 26699u) | 1u;\n"
		"  h ^= h << 13; h ^= h >> 17; h ^= h << 5;\n"
		"  h *= 1664525u; h ^= h >> 15;\n"
		"  color = vec4(float(h & 255u), float((h >> 8) & 255u),\n"
		"               float((h >> 16) & 255u), 255.0) / 255.0;\n"
		"}\n";
	static const EGLint ctx_attr[] = { EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE };
	uint64_t mod = gbm_bo_get_modifier(bo);
	EGLint img_attr[] = {
		EGL_WIDTH, w, EGL_HEIGHT, h,
		EGL_LINUX_DRM_FOURCC_EXT, DRM_FORMAT_XRGB8888,
		EGL_DMA_BUF_PLANE0_FD_EXT, gbm_bo_get_fd(bo),
		EGL_DMA_BUF_PLANE0_OFFSET_EXT, gbm_bo_get_offset(bo, 0),
		EGL_DMA_BUF_PLANE0_PITCH_EXT, gbm_bo_get_stride(bo),
		EGL_DMA_BUF_PLANE0_MODIFIER_LO_EXT, (EGLint)mod,
		EGL_DMA_BUF_PLANE0_MODIFIER_HI_EXT, (EGLint)(mod >> 32),
		EGL_NONE
	};
	PFNEGLCREATEIMAGEKHRPROC create_image =
		(void *)eglGetProcAddress("eglCreateImageKHR");
	PFNGLEGLIMAGETARGETRENDERBUFFERSTORAGEOESPROC image_to_rb =
		(void *)eglGetProcAddress("glEGLImageTargetRenderbufferStorageOES");
	EGLDisplay dpy = eglGetPlatformDisplay(EGL_PLATFORM_GBM_KHR, gbm, NULL);
	EGLContext ctx;
	EGLImageKHR img;
	GLuint prog, rb, fbo;

	if (!eglInitialize(dpy, NULL, NULL) || !eglBindAPI(EGL_OPENGL_ES_API))
		errx(1, "no EGL display");
	ctx = eglCreateContext(dpy, EGL_NO_CONFIG_KHR, EGL_NO_CONTEXT, ctx_attr);
	if (!eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx))
		errx(1, "no GLES context");
	if (!create_image || !image_to_rb)
		errx(1, "missing EGL or GLES extension");
	img = create_image(dpy, EGL_NO_CONTEXT, EGL_LINUX_DMA_BUF_EXT, NULL, img_attr);
	if (img == EGL_NO_IMAGE_KHR)
		errx(1, "cannot import the buffer: 0x%x", eglGetError());

	glGenRenderbuffers(1, &rb);
	glBindRenderbuffer(GL_RENDERBUFFER, rb);
	image_to_rb(GL_RENDERBUFFER, img);
	glGenFramebuffers(1, &fbo);
	glBindFramebuffer(GL_FRAMEBUFFER, fbo);
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
				  GL_RENDERBUFFER, rb);
	if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
		errx(1, "cannot render to the buffer");

	prog = glCreateProgram();
	glAttachShader(prog, shader(GL_VERTEX_SHADER, vs));
	glAttachShader(prog, shader(GL_FRAGMENT_SHADER, fs));
	glLinkProgram(prog);
	glUseProgram(prog);
	glViewport(0, 0, w, h);
	glDrawArrays(GL_TRIANGLES, 0, 3);
	glFinish();
	if (glGetError() != GL_NO_ERROR)
		errx(1, "drawing failed");
}

/* Wait for the next vblank of this CRTC and return the frame counter */
static unsigned int next_frame(int kms, int pipe)
{
	drmVBlank vbl = {
		.request.type = DRM_VBLANK_RELATIVE |
				((pipe << DRM_VBLANK_HIGH_CRTC_SHIFT) &
				 DRM_VBLANK_HIGH_CRTC_MASK),
		.request.sequence = 1,
	};

	if (drmWaitVBlank(kms, &vbl))
		err(1, "cannot wait for vblank");
	return vbl.reply.sequence;
}

static void count(const char *what, int kms, int pipe, int seconds)
{
	unsigned int first = next_frame(kms, pipe), last = first;
	unsigned long irqs = vop_interrupts(), frames;
	double start = now(), t;

	while (now() - start < seconds)
		last = next_frame(kms, pipe);
	irqs = vop_interrupts() - irqs;
	t = now() - start;
	frames = last - first;
	printf("  %-20s %4lu frames, %7lu interrupts, %9.0f POST_BUF_EMPTY/s, %6.1f per frame\n",
	       what, frames, irqs, ((double)irqs - frames) / t,
	       ((double)irqs - frames) / frames);
}

int main(int argc, char **argv)
{
	uint64_t mod = DRM_FORMAT_MOD_ARM_AFBC(AFBC_FORMAT_MOD_BLOCK_SIZE_16x16 |
					       AFBC_FORMAT_MOD_YTR |
					       AFBC_FORMAT_MOD_SPARSE);
	uint32_t handles[4] = { 0 }, pitches[4] = { 0 }, offsets[4] = { 0 }, fb;
	int w = 3840, h = 2160, hz = 120, threads = 4, seconds = 3, opt, kms, pipe = -1;
	uint64_t mods[4] = { 0 };
	double rates[MAX_THREADS] = { 0 }, total = 0;
	pthread_t tid[MAX_THREADS];
	drmModeConnector *conn = NULL;
	drmModeModeInfo *mode = NULL;
	drmModeEncoder *enc;
	drmModeCrtc *old;
	drmModeRes *res;
	struct gbm_device *gbm;
	struct gbm_bo *bo;

	while ((opt = getopt(argc, argv, "lm:t:s:")) != -1) {
		if (opt == 'l')
			mod = DRM_FORMAT_MOD_LINEAR;
		else if (opt == 'm' && sscanf(optarg, "%dx%d@%d", &w, &h, &hz) == 3)
			continue;
		else if (opt == 't')
			threads = atoi(optarg);
		else if (opt == 's')
			seconds = atoi(optarg);
		else
			errx(1, "usage: %s [-l] [-m WxH@Hz] [-t threads] [-s seconds]",
			     argv[0]);
	}
	if (threads < 1 || threads > MAX_THREADS || seconds < 1 || hz < 1)
		errx(1, "bad argument");

	kms = open_drm("rockchip", "card", 0);
	if (drmSetMaster(kms))
		err(1, "another program holds the display");
	res = drmModeGetResources(kms);
	if (!res)
		err(1, "no KMS resources");
	for (int i = 0; i < res->count_connectors && !mode; i++) {
		conn = drmModeGetConnector(kms, res->connectors[i]);
		if (!conn || conn->connection != DRM_MODE_CONNECTED || !conn->encoder_id)
			continue;
		for (int j = 0; j < conn->count_modes && !mode; j++)
			if (conn->modes[j].hdisplay == w && conn->modes[j].vdisplay == h &&
			    conn->modes[j].vrefresh == (uint32_t)hz)
				mode = &conn->modes[j];
	}
	if (!mode)
		errx(1, "no active connector with mode %dx%d@%d", w, h, hz);
	enc = drmModeGetEncoder(kms, conn->encoder_id);
	if (!enc || !enc->crtc_id)
		errx(1, "the connector has no CRTC");
	old = drmModeGetCrtc(kms, enc->crtc_id);
	for (int i = 0; i < res->count_crtcs; i++)
		if (res->crtcs[i] == enc->crtc_id)
			pipe = i;

	gbm = gbm_create_device(open_drm("panthor", "renderD", 128));
	if (!gbm)
		errx(1, "no GBM device");
	bo = gbm_bo_create_with_modifiers2(gbm, w, h, GBM_FORMAT_XRGB8888, &mod, 1,
					   GBM_BO_USE_SCANOUT | GBM_BO_USE_RENDERING);
	if (!bo)
		err(1, "cannot allocate the buffer");
	/* Mesa may fall back to linear without an error */
	if (gbm_bo_get_modifier(bo) != mod)
		errx(1, "got modifier 0x%llx instead of 0x%llx",
		     (unsigned long long)gbm_bo_get_modifier(bo),
		     (unsigned long long)mod);
	draw_noise(gbm, bo, w, h);

	if (drmPrimeFDToHandle(kms, gbm_bo_get_fd(bo), &handles[0]))
		err(1, "cannot import the buffer into KMS");
	pitches[0] = gbm_bo_get_stride(bo);
	offsets[0] = gbm_bo_get_offset(bo, 0);
	mods[0] = mod;
	if (drmModeAddFB2WithModifiers(kms, w, h, DRM_FORMAT_XRGB8888, handles, pitches,
				       offsets, mods, &fb, DRM_MODE_FB_MODIFIERS))
		err(1, "cannot create the framebuffer");
	if (drmModeSetCrtc(kms, enc->crtc_id, fb, 0, 0, &conn->connector_id, 1, mode))
		err(1, "cannot set the mode");
	sleep(3);	/* link training */

	printf("%dx%d@%d, modifier 0x%llx\n", w, h, hz, (unsigned long long)mod);
	count("memory idle", kms, pipe, seconds);
	for (int i = 0; i < threads; i++)
		if (pthread_create(&tid[i], NULL, copy_memory, &rates[i]))
			errx(1, "cannot start a thread");
	sleep(1);
	count("CPU copying memory", kms, pipe, seconds);
	stop = true;
	for (int i = 0; i < threads; i++) {
		pthread_join(tid[i], NULL);
		total += rates[i];
	}
	printf("  %d threads copied %.1f GB/s\n", threads, total);

	if (old && old->mode_valid && old->buffer_id)
		drmModeSetCrtc(kms, old->crtc_id, old->buffer_id, old->x, old->y,
			       &conn->connector_id, 1, &old->mode);
	drmDropMaster(kms);
	return 0;
}
