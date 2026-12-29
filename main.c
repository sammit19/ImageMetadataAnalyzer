#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define PATH_SIZE 260
#define EXIF_LIMIT 1000000UL

typedef struct
{
    char filename[PATH_SIZE];
    long file_size;
    unsigned int width, height;
    int has_exif, has_gps;
    char make[80], model[80], date[80];
    double latitude, longitude;
} ImageInfo;

/* Function declarations */
void show_menu(void);
int read_line(const char prompt[], char text[], size_t size);
int analyze_image(const char filename[], ImageInfo *info);
int get_jpeg_dimensions(const char filename[], unsigned int *width, unsigned int *height);
int read_exif(const char filename[], ImageInfo *info);
int parse_tiff(const unsigned char data[], size_t length, ImageInfo *info);
void show_image_info(const ImageInfo *info);
void show_privacy_report(const ImageInfo *info);
int risk_score(const ImageInfo *info);

/* Read a line of input safely. */
int read_line(const char prompt[], char text[], size_t size)
{
    size_t n;
    int ch;

    printf("%s", prompt);
    if (fgets(text, (int)size, stdin) == NULL)
        return 0;

    n = strlen(text);
    if (n > 0 && text[n - 1] == '\n')
        text[n - 1] = '\0';
    else
        while ((ch = getchar()) != '\n' && ch != EOF)
            ;

    return 1;
}

/* Read a 16-bit TIFF number. */
unsigned int tiff16(const unsigned char data[], size_t length,
                    unsigned long pos, int little, int *ok)
{
    if (pos > length || length - (size_t)pos < 2)
    {
        *ok = 0;
        return 0;
    }
    *ok = 1;
    if (little)
        return (unsigned int)data[pos] | ((unsigned int)data[pos + 1] << 8);
    return ((unsigned int)data[pos] << 8) | data[pos + 1];
}

/* Read a 32-bit TIFF number. */
unsigned long tiff32(const unsigned char data[], size_t length,
                     unsigned long pos, int little, int *ok)
{
    if (pos > length || length - (size_t)pos < 4)
    {
        *ok = 0;
        return 0;
    }
    *ok = 1;
    if (little)
        return (unsigned long)data[pos] |
               ((unsigned long)data[pos + 1] << 8) |
               ((unsigned long)data[pos + 2] << 16) |
               ((unsigned long)data[pos + 3] << 24);
    return ((unsigned long)data[pos] << 24) |
           ((unsigned long)data[pos + 1] << 16) |
           ((unsigned long)data[pos + 2] << 8) | data[pos + 3];
}

/* Copy an ASCII EXIF value into a destination array. */
void copy_ascii(const unsigned char data[], size_t length,
                unsigned long entry, int little,
                char output[], size_t output_size)
{
    int ok;
    unsigned int type;
    unsigned long count, start;
    size_t copy_size;

    if (output_size == 0)
        return;
    output[0] = '\0';

    type = tiff16(data, length, entry + 2, little, &ok);
    if (!ok || type != 2)
        return;
    count = tiff32(data, length, entry + 4, little, &ok);
    if (!ok || count == 0)
        return;

    if (count <= 4)
        start = entry + 8;
    else
        start = tiff32(data, length, entry + 8, little, &ok);

    if (!ok || start > length || count > length - (size_t)start)
        return;

    copy_size = (size_t)count;
    if (copy_size >= output_size)
        copy_size = output_size - 1;
    memcpy(output, data + start, copy_size);
    output[copy_size] = '\0';
}

/* Read GPS degrees, minutes and seconds from a TIFF rational value. */
int gps_value(const unsigned char data[], size_t length,
              unsigned long entry, int little, double *result)
{
    int ok, i;
    unsigned int type;
    unsigned long count, start, numerator, denominator;
    double part[3];

    type = tiff16(data, length, entry + 2, little, &ok);
    if (!ok || type != 5)
        return 0;
    count = tiff32(data, length, entry + 4, little, &ok);
    if (!ok || count < 3)
        return 0;
    start = tiff32(data, length, entry + 8, little, &ok);
    if (!ok || start > length || length - (size_t)start < 24)
        return 0;

    for (i = 0; i < 3; i++)
    {
        numerator = tiff32(data, length, start + (unsigned long)i * 8, little, &ok);
        if (!ok)
            return 0;
        denominator = tiff32(data, length, start + (unsigned long)i * 8 + 4, little, &ok);
        if (!ok || denominator == 0)
            return 0;
        part[i] = (double)numerator / (double)denominator;
    }
    *result = part[0] + part[1] / 60.0 + part[2] / 3600.0;
    return 1;
}

/* Read one EXIF directory: 0 = main, 1 = photo, 2 = GPS. */
int parse_ifd(const unsigned char data[], size_t length, unsigned long offset,
              int little, int kind, ImageInfo *info)
{
    int ok, i, got_lat = 0, got_lon = 0;
    unsigned int entries, tag, type;
    unsigned long count, entry, exif_ifd = 0, gps_ifd = 0;
    char lat_ref[8] = "N", lon_ref[8] = "E";
    double lat = 0.0, lon = 0.0;

    entries = tiff16(data, length, offset, little, &ok);
    if (!ok || offset > length || length - (size_t)offset < 2 + (size_t)entries * 12)
        return 0;

    for (i = 0; i < (int)entries; i++)
    {
        entry = offset + 2 + (unsigned long)i * 12;
        tag = tiff16(data, length, entry, little, &ok);
        if (!ok) continue;
        type = tiff16(data, length, entry + 2, little, &ok);
        if (!ok) continue;
        count = tiff32(data, length, entry + 4, little, &ok);
        if (!ok) continue;

        if (kind == 0)
        {
            if (tag == 0x010F) copy_ascii(data, length, entry, little, info->make, sizeof(info->make));
            else if (tag == 0x0110) copy_ascii(data, length, entry, little, info->model, sizeof(info->model));
            else if (tag == 0x0132) copy_ascii(data, length, entry, little, info->date, sizeof(info->date));
            else if (tag == 0x8769 && type == 4 && count == 1) exif_ifd = tiff32(data, length, entry + 8, little, &ok);
            else if (tag == 0x8825 && type == 4 && count == 1) gps_ifd = tiff32(data, length, entry + 8, little, &ok);
        }
        else if (kind == 1 && (tag == 0x9003 || tag == 0x9004) && info->date[0] == '\0')
            copy_ascii(data, length, entry, little, info->date, sizeof(info->date));
        else if (kind == 2)
        {
            if (tag == 1) copy_ascii(data, length, entry, little, lat_ref, sizeof(lat_ref));
            else if (tag == 2) got_lat = gps_value(data, length, entry, little, &lat);
            else if (tag == 3) copy_ascii(data, length, entry, little, lon_ref, sizeof(lon_ref));
            else if (tag == 4) got_lon = gps_value(data, length, entry, little, &lon);
        }
    }

    if (kind == 0)
    {
        if (exif_ifd) parse_ifd(data, length, exif_ifd, little, 1, info);
        if (gps_ifd) parse_ifd(data, length, gps_ifd, little, 2, info);
    }
    else if (kind == 2 && got_lat && got_lon)
    {
        if (lat_ref[0] == 'S') lat = -lat;
        if (lon_ref[0] == 'W') lon = -lon;
        info->latitude = lat;
        info->longitude = lon;
        info->has_gps = 1;
    }
    return 1;
}

/* Parse the TIFF data stored inside a JPEG EXIF block. */
int parse_tiff(const unsigned char data[], size_t length, ImageInfo *info)
{
    int little, ok;
    unsigned int magic;
    unsigned long first_ifd;

    if (length < 8) return 0;
    if (data[0] == 'I' && data[1] == 'I') little = 1;
    else if (data[0] == 'M' && data[1] == 'M') little = 0;
    else return 0;

    magic = tiff16(data, length, 2, little, &ok);
    if (!ok || magic != 42) return 0;
    first_ifd = tiff32(data, length, 4, little, &ok);
    if (!ok || !parse_ifd(data, length, first_ifd, little, 0, info)) return 0;
    info->has_exif = 1;
    return 1;
}

/* Find JPEG EXIF data in APP1 segments. */
int read_exif(const char filename[], ImageInfo *info)
{
    FILE *fp;
    int marker, a, b;
    unsigned int segment_length;
    unsigned long payload;
    unsigned char *block;
    int found = 0;

    fp = fopen(filename, "rb");
    if (fp == NULL) return 0;
    if (fseek(fp, 2L, SEEK_SET) != 0) { fclose(fp); return 0; }

    while ((a = fgetc(fp)) != EOF)
    {
        if (a != 0xFF) continue;
        marker = fgetc(fp);
        while (marker == 0xFF) marker = fgetc(fp);
        if (marker == EOF || marker == 0xD9 || marker == 0xDA) break;
        if (marker == 0xD8 || marker == 0x01 || (marker >= 0xD0 && marker <= 0xD7)) continue;
        a = fgetc(fp); b = fgetc(fp);
        if (a == EOF || b == EOF) break;
        segment_length = (unsigned int)((a << 8) | b);
        if (segment_length < 2) break;
        payload = segment_length - 2;

        if (marker == 0xE1 && payload >= 14 && payload <= EXIF_LIMIT)
        {
            block = (unsigned char *)malloc((size_t)payload);
            if (block == NULL) break;
            if (fread(block, 1, (size_t)payload, fp) != payload)
            {
                free(block);
                break;
            }
            if (memcmp(block, "Exif\0\0", 6) == 0)
                found = parse_tiff(block + 6, (size_t)payload - 6, info);
            free(block);
            if (found) break;
        }
        else if (fseek(fp, (long)payload, SEEK_CUR) != 0)
            break;
    }
    fclose(fp);
    return found;
}

/* Read dimensions from a JPEG Start-of-Frame segment. */
int get_jpeg_dimensions(const char filename[], unsigned int *width, unsigned int *height)
{
    FILE *fp;
    int ch, marker, high, low;
    unsigned int length;
    unsigned char data[5];

    *width = *height = 0;
    fp = fopen(filename, "rb");
    if (fp == NULL) return 0;
    if (fseek(fp, 2L, SEEK_SET) != 0) { fclose(fp); return 0; }

    while ((ch = fgetc(fp)) != EOF)
    {
        if (ch != 0xFF) continue;
        marker = fgetc(fp);
        while (marker == 0xFF) marker = fgetc(fp);
        if (marker == EOF || marker == 0xD9 || marker == 0xDA) break;
        if (marker == 0xD8 || marker == 0x01 || (marker >= 0xD0 && marker <= 0xD7)) continue;
        high = fgetc(fp); low = fgetc(fp);
        if (high == EOF || low == EOF) break;
        length = (unsigned int)((high << 8) | low);
        if (length < 2) break;

        if (marker == 0xC0 || marker == 0xC1 || marker == 0xC2 ||
            marker == 0xC3 || marker == 0xC5 || marker == 0xC6 ||
            marker == 0xC7 || marker == 0xC9 || marker == 0xCA ||
            marker == 0xCB || marker == 0xCD || marker == 0xCE || marker == 0xCF)
        {
            if (length < 7 || fread(data, 1, 5, fp) != 5) break;
            *height = ((unsigned int)data[1] << 8) | data[2];
            *width = ((unsigned int)data[3] << 8) | data[4];
            fclose(fp);
            return (*width > 0 && *height > 0);
        }
        if (fseek(fp, (long)(length - 2), SEEK_CUR) != 0) break;
    }
    fclose(fp);
    return 0;
}

/* Analyze a JPEG and store results in the structure. */
int analyze_image(const char filename[], ImageInfo *info)
{
    FILE *fp;
    unsigned char signature[3];

    memset(info, 0, sizeof(*info));
    strncpy(info->filename, filename, sizeof(info->filename) - 1);
    fp = fopen(filename, "rb");
    if (fp == NULL) return 0;
    if (fread(signature, 1, 3, fp) != 3 ||
        signature[0] != 0xFF || signature[1] != 0xD8 || signature[2] != 0xFF)
    {
        fclose(fp);
        return 0;
    }
    fclose(fp);

    fp = fopen(filename, "rb");
    if (fp == NULL) return 0;
    if (fseek(fp, 0L, SEEK_END) != 0) { fclose(fp); return 0; }
    info->file_size = ftell(fp);
    fclose(fp);
    if (info->file_size < 0) return 0;

    get_jpeg_dimensions(filename, &info->width, &info->height);
    read_exif(filename, info);
    return 1;
}

/* Display the extracted image information. */
void show_image_info(const ImageInfo *info)
{
    printf("\nIMAGE ANALYSIS RESULTS\n");
    printf("----------------------------------------\n");
    printf("File: %s\n", info->filename);
    printf("Format: JPEG\n");
    printf("File size: %ld bytes (%.2f KB)\n", info->file_size, info->file_size / 1024.0);
    if (info->width && info->height)
        printf("Dimensions: %u x %u pixels\n", info->width, info->height);
    else
        printf("Dimensions: Not available\n");

    printf("\nEXIF METADATA\n");
    printf("----------------------------------------\n");
    if (!info->has_exif)
        printf("No readable EXIF metadata was found.\n");
    else
    {
        printf("Camera make: %s\n", info->make[0] ? info->make : "Not recorded");
        printf("Camera model: %s\n", info->model[0] ? info->model : "Not recorded");
        printf("Date/time taken: %s\n", info->date[0] ? info->date : "Not recorded");
        if (info->has_gps)
            printf("GPS coordinates: %.6f, %.6f\n", info->latitude, info->longitude);
        else
            printf("GPS coordinates: Not found\n");
    }
}

/* Calculate a simple project-specific privacy score from 0 to 5. */
int risk_score(const ImageInfo *info)
{
    int score = 0;
    if (info->has_gps) score += 3;
    if (info->date[0]) score += 1;
    if (info->make[0] || info->model[0]) score += 1;
    return score;
}

/* Explain what metadata may reveal and show the risk level. */
void show_privacy_report(const ImageInfo *info)
{
    int score;
    const char *level;

    printf("\nPRIVACY RISK REPORT\n");
    printf("----------------------------------------\n");
    if (!info->has_exif)
    {
        printf("No readable EXIF metadata was found.\n");
        printf("This does not guarantee that the image contains no personal information.\n");
        printf("Risk assessment: INCOMPLETE (no readable EXIF data)\n");
        return;
    }

    if (info->has_gps)
        printf("[FOUND] GPS location: %.6f, %.6f\n", info->latitude, info->longitude);
    else
        printf("[NOT FOUND] GPS location data\n");

    if (info->date[0])
        printf("[FOUND] Date/time: %s\n", info->date);
    else
        printf("[NOT FOUND] Date/time information\n");

    if (info->make[0] || info->model[0])
        printf("[FOUND] Camera/device information\n");
    else
        printf("[NOT FOUND] Camera/device information\n");

    score = risk_score(info);
    if (score == 0) level = "LOW";
    else if (score <= 2) level = "MEDIUM";
    else level = "HIGH";

    printf("\nPrivacy risk score: %d / 5\n", score);
    printf("Overall privacy risk: %s\n", level);
    printf("Note: This is a simple educational scoring method, not an official security standard.\n");
}

void show_menu(void)
{
    printf("\n========================================\n");
    printf("       JPEG METADATA ANALYZER\n");
    printf("========================================\n");
    printf("1. Analyze an image\n");
    printf("2. View privacy report\n");
    printf("3. Exit\n");
}

int main(void)
{
    char choice_text[20];
    char filename[PATH_SIZE];
    int choice = 0, analyzed = 0;
    ImageInfo image;

    memset(&image, 0, sizeof(image));
    do
    {
        show_menu();
        if (!read_line("\nEnter your choice: ", choice_text, sizeof(choice_text)))
            break;
        if (sscanf(choice_text, "%d", &choice) != 1)
            choice = 0;

        switch (choice)
        {
            case 1:
                if (!read_line("Enter JPEG file path: ", filename, sizeof(filename)))
                    break;
                if (analyze_image(filename, &image))
                {
                    analyzed = 1;
                    show_image_info(&image);
                }
                else
                    printf("\nUnable to open a valid JPEG file. Check the path and format.\n");
                break;
            case 2:
                if (analyzed)
                    show_privacy_report(&image);
                else
                    printf("\nPlease analyze an image first using option 1.\n");
                break;
            case 3:
                printf("\nExiting JPEG Metadata Analyzer.\n");
                break;
            default:
                printf("\nInvalid choice. Enter 1, 2 or 3.\n");
        }
    } while (choice != 3);

    return 0;
}
