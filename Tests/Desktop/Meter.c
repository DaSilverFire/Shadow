// Local QA only. Compare resource counts for one Shadow executable, without
// sampling user input, screen content, other applications or requiring root.
#include <libproc.h>
#include <sys/resource.h>
#include <mach/mach_time.h>
#include <time.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include <unistd.h>
#include <math.h>
#include <errno.h>

static int read_usage(int pid, struct rusage_info_v6 *info) {
    memset(info, 0, sizeof(*info));
    return proc_pid_rusage(pid, RUSAGE_INFO_V6, (rusage_info_t *)info);
}
static uint64_t total(struct rusage_info_v6 v) {
    return v.ri_user_time + v.ri_system_time;
}
// Determine the unit of this installed kernel's process counters by
// checking our own counter against CLOCK_PROCESS_CPUTIME_ID.
static double cpu_scale(void) {
    struct rusage_info_v6 a, b;
    if (read_usage(getpid(), &a))
        return NAN;
    uint64_t t = clock_gettime_nsec_np(CLOCK_PROCESS_CPUTIME_ID);
    volatile double accumulator = 0;
    for (int i = 1; i <= 2800000; i++)
        accumulator += 1. / (1. + i);
    double ns = clock_gettime_nsec_np(CLOCK_PROCESS_CPUTIME_ID) - t;
    if (read_usage(getpid(), &b) || total(b) <= total(a))
        return NAN;
    mach_timebase_info_data_t info;
    mach_timebase_info(&info);
    const double mach = (double)info.numer / info.denom;
    const double measured = ns / (total(b) - total(a));
    const double factor = fabs(measured - mach) < fabs(measured - 1.) ? mach : 1.;
    if (fabs(measured - factor) > .13 * factor)
        return NAN;
    return factor;
}
int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--calibrate")) {
        double scale = cpu_scale();
        printf("%.5f ns per process time unit\n", scale);
        return isfinite(scale) ? 0 : 4;
    }
    if (argc != 3) {
        fprintf(stderr, "Usage: meter <Shadow PID> <seconds>\n");
        return 2;
    }
    int pid = atoi(argv[1]);
    double duration = atof(argv[2]);
    if (pid <= 1 || !isfinite(duration) || duration < 0.5 || duration > 120)
        return 3;
    char executable[PROC_PIDPATHINFO_MAXSIZE] = {0};
    if (proc_pidpath(pid, executable, sizeof(executable)) <= 0)
        return 3;
    const char *name = strrchr(executable, '/');
    if (!name || strcmp(name, "/Shadow"))
        return 3;
    double factor = cpu_scale();
    if (!isfinite(factor))
        return 4;
    struct rusage_info_v6 a, b;
    uint64_t start = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
    if (read_usage(pid, &a))
        return 5;
    struct timespec delay = {(time_t)duration, (long)(fmod(duration, 1.) * 1e9)};
    while (nanosleep(&delay, &delay) < 0 && errno == EINTR) {
    }
    if (read_usage(pid, &b) || a.ri_proc_start_abstime != b.ri_proc_start_abstime)
        return 6;
    double elapsed = (clock_gettime_nsec_np(CLOCK_UPTIME_RAW) - start) / 1.e9;
    double mib = 1048576.;
    struct proc_archinfo arch = {0};
    int archReady = proc_pidinfo(pid, PROC_PIDARCHINFO, 0, &arch, sizeof arch);
    const char *architecture = archReady <= 0                      ? "unknown"
                               : arch.p_cputype == CPU_TYPE_X86_64 ? "x86_64"
                               : arch.p_cputype == CPU_TYPE_ARM64  ? "arm64"
                                                                   : "other";
    printf("{\"architecture\":\"%s\",", architecture);
    printf("\"elapsedSeconds\":%.4f,\"cpuPercentOfOneCore\":%.4f,"
           "\"physicalMiB\":%.2f,\"residentMiB\":%.2f,\"peakPhysicalMiB\":%.2f,"
           "\"interruptWakeups\":%llu,\"diskReadBytes\":%llu,\"diskWriteBytes\":%llu,"
           "\"reportedProcessEnergyNanojoules\":%llu}\n",
           elapsed, (total(b) - total(a)) * factor / 1e7 / elapsed, b.ri_phys_footprint / mib,
           b.ri_resident_size / mib, b.ri_lifetime_max_phys_footprint / mib,
           b.ri_interrupt_wkups - a.ri_interrupt_wkups, b.ri_diskio_bytesread - a.ri_diskio_bytesread,
           b.ri_diskio_byteswritten - a.ri_diskio_byteswritten, b.ri_energy_nj - a.ri_energy_nj);
    return 0;
}
