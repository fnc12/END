#!/usr/bin/env bash
# Runs a command (a game, the editor, a map builder) with a time limit, for CI on macOS and Linux.
#
# Usage:
#   scripts/ci/run-with-timeout.sh <seconds> <command> [arguments...]
#
# The command runs in the foreground with the caller's stdin, stdout and stderr and its exit code is passed through.
# When it is still running after <seconds>, the command and every process it started get SIGTERM, 10 s later
# SIGKILL, the line "TIMEOUT: <command> after <seconds> s" goes to stderr and the exit code is 124 (as timeout(1)).
# A signal that ends this script (a cancelled CI step) ends the command's processes too.
# Seconds below 1 are an error (exit 125). perl (macOS and every Linux image here have it) does the waiting: macOS
# has no timeout(1).
set -uo pipefail

if [[ $# -lt 2 ]] || ! [[ "$1" =~ ^[0-9]+$ ]] || (( $1 < 1 )); then
    echo "usage: $0 <seconds> <command> [arguments...]" >&2
    exit 125
fi

exec perl -e '
use strict;
use warnings;
use POSIX qw(:sys_wait_h);

my $seconds = shift @ARGV;
my $child = fork();
die "run-with-timeout: fork failed: $!\n" unless defined $child;
if ($child == 0) {
    exec { $ARGV[0] } @ARGV or do { print STDERR "run-with-timeout: cannot run $ARGV[0]: $!\n"; POSIX::_exit(127); };
}

# The child and all its descendants (ps: pid and parent pid of every process).
sub tree {
    my ($root) = @_;
    my %children;
    for my $line (`ps -A -o pid= -o ppid=`) {
        my ($pid, $ppid) = $line =~ /(\d+)\s+(\d+)/ or next;
        push @{ $children{$ppid} }, $pid;
    }
    my @all = ($root);
    for (my $i = 0; $i < @all; ++$i) {
        push @all, @{ $children{ $all[$i] } || [] };
    }
    return @all;
}

sub stop_tree {
    my @pids = tree($child);
    kill "TERM", @pids;
    for (1 .. 100) {
        return if waitpid($child, WNOHANG) == $child && !grep { kill 0, $_ } @pids;
        select(undef, undef, undef, 0.1);
    }
    kill "KILL", grep { kill 0, $_ } (@pids, tree($child));
    waitpid($child, 0);
}

for my $signal (qw(TERM INT HUP)) {
    $SIG{$signal} = sub { stop_tree(); exit 128 + 15; };
}

my $deadline = time() + $seconds;
while (1) {
    my $done = waitpid($child, WNOHANG);
    if ($done == $child) {
        exit(WIFEXITED($?) ? WEXITSTATUS($?) : 128 + WTERMSIG($?));
    }
    if (time() >= $deadline) {
        stop_tree();
        print STDERR "TIMEOUT: @ARGV after $seconds s\n";
        exit 124;
    }
    select(undef, undef, undef, 0.2);
}
' "$@"
