#define _POSIX_C_SOURCE 199309L
#include <stdio.h>
#include <gpiod.h>
#include <string.h>
#include <errno.h>
#include <stdlib.h>
#include <assert.h>
#include <time.h>
#include <stdint.h>
#include <unistd.h>

#define GPIO_CHIP_PATH "/dev/gpiochip0"
#define GPIO_LINE_OFFSET 28

// Get current time in nanoseconds - inline for zero call overhead
static inline uint64_t get_time_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + ts.tv_nsec;
}

// Pure busy-wait for nanoseconds - inline for minimal overhead
static inline void nsleep(uint64_t nanoseconds) {
    uint64_t start = get_time_ns();
    uint64_t target = start + nanoseconds;
    while (get_time_ns() < target) {
        // Spin - compiler will optimize this tight loop
    }
}

/*
 * Debug function: prints consumer name for gpio line
 * NOTE: consumer name by default is NULL unless we explicitly set it for a line
 */
static void print_consumer_name(struct gpiod_chip* chip, struct gpiod_chip_info* chip_info, const unsigned int line_offset)
{
	struct gpiod_line_info* line_info = gpiod_chip_watch_line_info(chip, line_offset);
	assert(line_info != NULL);
	const char* consumer_name = gpiod_line_info_get_consumer(line_info);
	if (consumer_name) {
		printf("Chip name: %s\tConsumer name: %s\n", gpiod_chip_info_get_name(chip_info), consumer_name);
	} else {
		printf("Chip name: %s\tConsumer name: (nil)\n", gpiod_chip_info_get_name(chip_info));
	}
}

/*
 * Set value and consumer for the GPIO line at 'offset' in GPIO chip 'chip'
 */
static struct gpiod_line_request*
request_output_line(struct gpiod_chip* chip, const unsigned int offset, enum gpiod_line_value value, const char* consumer)
{
	struct gpiod_line_settings* settings = gpiod_line_settings_new();
	if (!settings) {
		return NULL;
	}

	gpiod_line_settings_set_direction(settings, GPIOD_LINE_DIRECTION_OUTPUT);
	gpiod_line_settings_set_output_value(settings, value);

	struct gpiod_line_config* line_config = gpiod_line_config_new();
	if (!line_config) {
		goto free_settings;
	}

	if (gpiod_line_config_add_line_settings(line_config, &offset, 1, settings)) {
		goto free_line_config;
	}

	struct gpiod_request_config* request_config;
	if (consumer) {
		request_config = gpiod_request_config_new();
		if (!request_config) {
			goto free_line_config;
		}

		gpiod_request_config_set_consumer(request_config, consumer);
	}

	struct gpiod_line_request* request = gpiod_chip_request_lines(chip, request_config, line_config);
	gpiod_request_config_free(request_config);

free_settings:
	gpiod_line_settings_free(settings);
free_line_config:
	gpiod_line_config_free(line_config);

	return request;
}

int main()
{
	printf("libgpiod API version: %s\n", gpiod_api_version());

	struct gpiod_chip* chip = gpiod_chip_open(GPIO_CHIP_PATH);
	if (!chip) {
		fprintf(stderr, "Failed to open chip: %s\n", strerror(errno));
		return EXIT_FAILURE;
	}
	
	struct gpiod_chip_info* chip_info = gpiod_chip_get_info(chip);
	if (!chip_info) {
		fprintf(stderr, "Failed to read info: %s\n", strerror(errno));
		return EXIT_FAILURE;
	}

	struct gpiod_line_request* request = request_output_line(chip, GPIO_LINE_OFFSET, GPIOD_LINE_VALUE_ACTIVE, "ARIJ-Bhai-led1-drive");
	if (!request) {
		fprintf(stderr, "Failed to get request: %s\n", strerror(errno));
		return EXIT_FAILURE;
	}

	enum gpiod_line_value current_value = GPIOD_LINE_VALUE_ACTIVE;
	gpiod_line_request_set_value(request, GPIO_LINE_OFFSET, current_value);
	// This is necessary because when line_request gets released
	// So does all our configuration and values (consumer name, value, direction etc...)
	for (;;) {
		nsleep(1000000000);
		switch (current_value) {
		case GPIOD_LINE_VALUE_ACTIVE:
			current_value = GPIOD_LINE_VALUE_INACTIVE;
			break;
		case GPIOD_LINE_VALUE_INACTIVE:
			current_value = GPIOD_LINE_VALUE_ACTIVE;
			break;
		}
		gpiod_line_request_set_value(request, GPIO_LINE_OFFSET, current_value);
	}
	print_consumer_name(chip, chip_info, GPIO_LINE_OFFSET);

	// cleanup
	gpiod_line_request_release(request);
	gpiod_chip_info_free(chip_info);
	gpiod_chip_close(chip);
	return EXIT_SUCCESS;
}

