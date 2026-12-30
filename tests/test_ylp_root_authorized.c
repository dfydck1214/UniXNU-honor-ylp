// Host test: ylp_ufs_root_authorized() extracted verbatim from scripts/ylp_ufs.c.txt.
#include <stdio.h>
#include <stdint.h>
typedef int32_t dev_t;
typedef int boolean_t;
#define NODEV ((dev_t)-1)
#define major(x) ((int32_t)(((uint32_t)(x) >> 24) & 0xff))
#define minor(x) ((int32_t)((x) & 0xffffff))
#define makedev(x, y) ((dev_t)(((uint32_t)(x) << 24) | (uint32_t)(y)))
struct vr_view { uint64_t generation; };
static struct { boolean_t ready; int bmajor; struct { int valid; } win[2]; } ylp_ufs;
static struct { struct vr_view view; int authenticated; } ylp_vr[2];
int ylp_ufs_root_authorized(dev_t device);
int
ylp_ufs_root_authorized(dev_t device)
{
	return ylp_ufs.ready && ylp_ufs.bmajor >= 0 &&
	    device != NODEV && major(device) == ylp_ufs.bmajor && minor(device) == 0 &&
	    ylp_ufs.win[0].valid && ylp_vr[0].authenticated &&
	    ylp_vr[0].view.generation == 1;
}

static int failures, checks;
#define CHECK(c) do { checks++; if (!(c)) { printf("FAIL %d %s\n", __LINE__, #c); failures++; } } while (0)
static void good(void) {
    ylp_ufs.ready = 1; ylp_ufs.bmajor = 3; ylp_ufs.win[0].valid = 1; ylp_ufs.win[1].valid = 1;
    ylp_vr[0].authenticated = 1; ylp_vr[0].view.generation = 1;
    ylp_vr[1].authenticated = 1; ylp_vr[1].view.generation = 1;
}
int main(void) {
    good(); CHECK(ylp_ufs_root_authorized(makedev(3, 0)) == 1);   /* the device-log case: major 3, minor 0 */
    good(); CHECK(ylp_ufs_root_authorized(makedev(3, 1)) == 0);   /* SystemOS window is never root */
    good(); CHECK(ylp_ufs_root_authorized(makedev(4, 0)) == 0);   /* other block driver */
    good(); CHECK(ylp_ufs_root_authorized(makedev(0, 0)) == 0);
    good(); CHECK(ylp_ufs_root_authorized(NODEV) == 0);
    good(); ylp_ufs.ready = 0;              CHECK(ylp_ufs_root_authorized(makedev(3, 0)) == 0);
    good(); ylp_ufs.win[0].valid = 0;       CHECK(ylp_ufs_root_authorized(makedev(3, 0)) == 0);
    good(); ylp_vr[0].authenticated = 0;    CHECK(ylp_ufs_root_authorized(makedev(3, 0)) == 0);
    good(); ylp_vr[0].view.generation = 0;  CHECK(ylp_ufs_root_authorized(makedev(3, 0)) == 0);
    good(); ylp_vr[0].view.generation = 2;  CHECK(ylp_ufs_root_authorized(makedev(3, 0)) == 0);
    good(); ylp_ufs.bmajor = -1;            CHECK(ylp_ufs_root_authorized(makedev(0xff, 0)) == 0);
    good(); ylp_vr[1].authenticated = 0;    CHECK(ylp_ufs_root_authorized(makedev(3, 0)) == 1);  /* root needs window 0 only */
    if (failures) { printf("%d/%d FAILED\n", failures, checks); return 1; }
    printf("root binding tests: %d/%d PASS\n", checks, checks);
    return 0;
}
