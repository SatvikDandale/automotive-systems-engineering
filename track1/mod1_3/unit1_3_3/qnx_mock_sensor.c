/*
 * Unit 1.3.3 — Minimal QNX Neutrino 8.0 Userspace Resource Manager (/dev/mock_sensor)
 *
 * Build (WSL2 after `source ~/qnx800/qnxsdp-env.sh`):
 *   qcc -Vgcc_ntox86_64 -std=c11 -D_QNX_SOURCE -Wall -Wextra -Wconversion -Werror -O2 \
 *       qnx_mock_sensor.c -o qnx_mock_sensor
 *
 * Contrasts directly with Module 1.2's Linux EL1 kernel module (mock_sensor.c):
 *   - Runs in normal userspace (EL0 / Ring 3).
 *   - Registers /dev/mock_sensor with the pathname manager via resmgr_attach().
 *   - Replies to client read() calls over synchronous QNX IPC (MsgReply).
 *   - If killed with SIGSEGV, ONLY this process dies — QNX stays alive!
 */

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/dispatch.h>
#include <sys/iofunc.h>
#include <sys/neutrino.h>
#include <time.h>
#include <unistd.h>

static uint64_t g_seq = 0;

static uint64_t monotonic_now_ns(void) {
    struct timespec ts;
    /* Read monotonic clock (seconds + nanoseconds; never jumps on NTP/wall-clock changes). */
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

/* Called whenever a client calls read() on /dev/mock_sensor. */
static int io_read(resmgr_context_t *ctp, io_read_t *msg, RESMGR_OCB_T *raw_ocb) {
    /* QNX defaults RESMGR_OCB_T to void; cast to the per-open-fd state (like Linux's struct file). */
    iofunc_ocb_t *ocb = (iofunc_ocb_t *)raw_ocb;
    /* Checks client open permissions (O_RDONLY/O_RDWR) and basic message validity. */
    int status = iofunc_read_verify(ctp, msg, ocb, NULL);
    if (status != EOK) {
        return status;
    }

    /* Reject extended read types (e.g., pread/offset variants) we don't implement. */
    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE) {
        return ENOSYS;
    }

    /* Return EOF after the first read so `cat /dev/mock_sensor` exits cleanly. */
    if (ocb->offset > 0) {
        /* Tell client 0 bytes were read (EOF) and reply with 0 data parts. */
        _IO_SET_READ_NBYTES(ctp, 0);
        return _RESMGR_NPARTS(0);
    }

    char buf[128];
    /* Format text into `buf` (at most sizeof(buf) bytes to avoid overflow); returns chars written. */
    const int len = snprintf(buf, sizeof(buf), "seq=%llu t_ns=%llu\n",
                             (unsigned long long)g_seq++,
                             (unsigned long long)monotonic_now_ns());
    if (len <= 0) {
        return EIO;
    }

    /* Never return more bytes than the client requested. */
    const size_t avail = (size_t)len;
    const size_t req = (size_t)msg->i.nbytes;
    const size_t nbytes = (req < avail) ? req : avail;

    ocb->offset += (off_t)nbytes;
    /* Copy `buf` straight into the waiting client's address space and unblock it. */
    MsgReply(ctp->rcvid, (ssize_t)nbytes, buf, nbytes);
    /* Tell the dispatch loop we already replied (don't send a second reply). */
    return _RESMGR_NOREPLY;
}

int main(void) {
    /* Create the IPC channel + dispatch handle that receives client requests. */
    dispatch_t *dpp = dispatch_create();
    if (dpp == NULL) {
        perror("dispatch_create");
        return EXIT_FAILURE;
    }

    /* Sizing hints for incoming IPC messages and scatter/gather reply parts. */
    resmgr_attr_t resmgr_attr;
    /* Zero-initialize the struct so unset fields aren't stack garbage. */
    memset(&resmgr_attr, 0, sizeof(resmgr_attr));
    resmgr_attr.nparts_max = 1;
    resmgr_attr.msg_max_size = 2048;

    /* Fill connect (open/stat) and I/O (read/write) callback tables with POSIX defaults. */
    resmgr_connect_funcs_t connect_funcs;
    resmgr_io_funcs_t io_funcs;
    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &connect_funcs,
                     _RESMGR_IO_NFUNCS, &io_funcs);
    /* Override only read(); everything else keeps QNX's default handler. */
    io_funcs.read = io_read;

    /* Metadata for the virtual file: named device, permissions 0666. */
    iofunc_attr_t attr;
    iofunc_attr_init(&attr, S_IFNAM | 0666, 0, 0);

    /* Register /dev/mock_sensor in the global pathname space and bind our callbacks. */
    const int id = resmgr_attach(dpp, &resmgr_attr, "/dev/mock_sensor",
                                 _FTYPE_ANY, 0,
                                 &connect_funcs, &io_funcs, &attr);
    if (id == -1) {
        perror("resmgr_attach(/dev/mock_sensor)");
        dispatch_destroy(dpp);
        return EXIT_FAILURE;
    }

    /* Per-thread scratch buffer holding the incoming message & receive ID (rcvid). */
    dispatch_context_t *ctp = dispatch_context_alloc(dpp);
    if (ctp == NULL) {
        perror("dispatch_context_alloc");
        dispatch_destroy(dpp);
        return EXIT_FAILURE;
    }

    printf("qnx_mock_sensor ready at /dev/mock_sensor (pid=%d)\n", getpid());
    /* Flush stdout now so the message appears immediately when run in background (`&`). */
    fflush(stdout);

    /* Event loop: sleep with 0% CPU until a client sends a message, then call our handler. */
    while (1) {
        ctp = dispatch_block(ctp); // This is MsgRecieve
        if (ctp == NULL) {
            perror("dispatch_block");
            break;
        }
        dispatch_handler(ctp);
    }

    /* Free allocated dispatch resources before exiting. */
    dispatch_context_free(ctp);
    dispatch_destroy(dpp);
    return EXIT_SUCCESS;
}
