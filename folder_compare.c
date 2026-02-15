#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <fcntl.h>

#define BUFFER_SIZE 8192
#define MAX_PATH 4096

typedef struct {
	int files_compared;
	int files_identical;
	int files_different;
	int missing_in_second;
	int missing_in_first;
	int errors;
} CompareStats;


int compare_files(const char *file1, const char *file2)
{
	int fd1, fd2;
	ssize_t bytes1, bytes2;
	unsigned char buf1[BUFFER_SIZE];
	unsigned char buf2[BUFFER_SIZE];

	fd1 = open(file1, O_RDONLY);
	if (fd1 < 0) {
		perror(file1);
		return (-1);
	}

	fd2 = open(file2, O_RDONLY);
	if (fd2 < 0) {
		perror(file2);
		close(fd1);
		return (-1);
	}

	while (1) {
		bytes1 = read(fd1, buf1, BUFFER_SIZE);
		bytes2 = read(fd2, buf2, BUFFER_SIZE);

		if (bytes1 < 0 || bytes2 < 0) {
			perror("read");
			close(fd1);
			close(fd2);
			return (-1);
		}

		if (bytes1 != bytes2) {
			close(fd1);
			close(fd2);
			return (0);
		}

		if (bytes1 == 0)
			break;

		if (memcmp(buf1, buf2, bytes1) != 0) {
			close(fd1);
			close(fd2);
			return (0);
		}
	}

	close(fd1);
	close(fd2);
	return (1);
}


void compare_directories(const char *dir1, const char *dir2, 
	const char *rel_path, CompareStats *stats)
{
	DIR *d1, *d2;
	struct dirent *entry1, *entry2;
	struct stat stat1, stat2;
	char path1[MAX_PATH], path2[MAX_PATH];
	char rel_subpath[MAX_PATH];
	int result;

	d1 = opendir(dir1);
	if (!d1) {
		perror(dir1);
		stats->errors++;
		return;
	}

	while ((entry1 = readdir(d1))) {
		if (strcmp(entry1->d_name, ".") == 0 || 
			strcmp(entry1->d_name, "..") == 0)
			continue;

		snprintf(path1, MAX_PATH, "%s/%s", dir1, entry1->d_name);
		snprintf(path2, MAX_PATH, "%s/%s", dir2, entry1->d_name);

		if (strlen(rel_path) > 0)
			snprintf(rel_subpath, MAX_PATH, "%s/%s", rel_path, entry1->d_name);
		else
			snprintf(rel_subpath, MAX_PATH, "%s", entry1->d_name);

		if (lstat(path1, &stat1) < 0) {
			perror(path1);
			stats->errors++;
			continue;
		}

		if (lstat(path2, &stat2) < 0) {
			printf("MISSING IN SECOND: %s\n", rel_subpath);
			stats->missing_in_second++;
			continue;
		}

		if (S_ISDIR(stat1.st_mode) && S_ISDIR(stat2.st_mode)) {
			compare_directories(path1, path2, rel_subpath, stats);
		} else if (S_ISREG(stat1.st_mode) && S_ISREG(stat2.st_mode)) {
			stats->files_compared++;
			result = compare_files(path1, path2);
			
			if (result == 1) {
				printf("IDENTICAL:  %s\n", rel_subpath);
				stats->files_identical++;
			} else if (result == 0) {
				printf("DIFFERENT:  %s\n", rel_subpath);
				stats->files_different++;
			} else {
				printf("ERROR:      %s\n", rel_subpath);
				stats->errors++;
			}
		} else if (S_ISLNK(stat1.st_mode) && S_ISLNK(stat2.st_mode)) {
			printf("SYMLINK:    %s\n", rel_subpath);
		} else {
			printf("TYPE MISMATCH: %s\n", rel_subpath);
		}
	}
	closedir(d1);

	d2 = opendir(dir2);
	if (!d2) {
		perror(dir2);
		stats->errors++;
		return;
	}

	while ((entry2 = readdir(d2))) {
		if (strcmp(entry2->d_name, ".") == 0 || 
			strcmp(entry2->d_name, "..") == 0)
			continue;

		snprintf(path1, MAX_PATH, "%s/%s", dir1, entry2->d_name);
		snprintf(path2, MAX_PATH, "%s/%s", dir2, entry2->d_name);

		if (lstat(path1, &stat1) < 0) {
			if (strlen(rel_path) > 0)
				snprintf(rel_subpath, MAX_PATH, "%s/%s", rel_path, entry2->d_name);
			else
				snprintf(rel_subpath, MAX_PATH, "%s", entry2->d_name);
			printf("MISSING IN FIRST:  %s\n", rel_subpath);
			stats->missing_in_first++;
		}
	}
	closedir(d2);
}

int main(int argc, char *argv[])
{
	struct stat stat1, stat2;
	CompareStats stats = {0};

	if (argc != 3) {
		fprintf(stderr, "Usage: %s <folder1> <folder2>\n", argv[0]);
		return (1);
	}

	if (lstat(argv[1], &stat1) < 0) {
		perror(argv[1]);
		return (1);
	}

	if (lstat(argv[2], &stat2) < 0) {
		perror(argv[2]);
		return (1);
	}

	if (!S_ISDIR(stat1.st_mode)) {
		fprintf(stderr, "Error: %s is not a directory\n", argv[1]);
		return (1);
	}

	if (!S_ISDIR(stat2.st_mode)) {
		fprintf(stderr, "Error: %s is not a directory\n", argv[2]);
		return (1);
	}

	printf("Comparing: %s vs %s\n\n", argv[1], argv[2]);
	compare_directories(argv[1], argv[2], "", &stats);

	printf("\n=== COMPARISON SUMMARY ===\n");
	printf("Files compared:      %d\n", stats.files_compared);
	printf("Identical files:     %d\n", stats.files_identical);
	printf("Different files:     %d\n", stats.files_different);
	printf("Missing in second:   %d\n", stats.missing_in_second);
	printf("Missing in first:    %d\n", stats.missing_in_first);
	printf("Errors:              %d\n", stats.errors);

	if (stats.files_different > 0 || stats.missing_in_first > 0 || 
		stats.missing_in_second > 0 || stats.errors > 0)
		return (1);
	return (0);
}
