# ImageMetadataAnalyzer

A C-based JPEG metadata analyzer that extracts EXIF information and
generates a basic privacy risk report.

## About the Project

ImageMetadataAnalyzer is an academic mini-project developed using the C
programming language. It analyzes JPEG images and extracts metadata
embedded within them, including camera details, timestamps, and GPS
coordinates when available.

## Features

-   Validates JPEG files.
-   Displays file size and image dimensions.
-   Extracts available EXIF metadata.
-   Retrieves camera make and model, date and time, and GPS coordinates
    when available.
-   Generates a basic privacy risk report.

## Technologies Used

-   C Programming Language
-   GCC Compiler
-   Standard C Libraries
-   JPEG and EXIF metadata parsing

## Project Structure

``` text
ImageMetadataAnalyzer/
├── main.c
├── images/
│   ├── sample.jpg
│   └── sample2.jpg
└── README.md
```

## Requirements

-   GCC compiler
-   Windows or Linux
-   JPEG image files

## Compilation and Execution

### Linux / Ubuntu

``` bash
gcc main.c -o main
./main
```

### Windows

``` bash
gcc main.c -o analyzer.exe
analyzer.exe
```

## How to Use

1.  Run the application.
2.  Select an option from the menu.
3.  Enter the path to a JPEG image.
4.  View the extracted metadata and privacy report.

Example image path:

``` text
images/sample2.jpg
```

## Privacy Risk Scoring

The application uses a simple custom scoring system:

  Metadata                Risk Points
  --------------------- -------------
  GPS Coordinates                   3
  Date and Time                     1
  Camera Make / Model               1

**Risk categories:** - **0 points:** Low Risk - **1--2 points:** Medium
Risk - **3--5 points:** High Risk

*This is an educational scoring mechanism, not an official security
standard.*

## Concepts Demonstrated

-   File handling
-   Functions and modular programming
-   Arrays and pointers
-   Structures
-   Binary file processing
-   Metadata extraction
-   Conditional statements and loops

## Limitations

-   Currently designed for JPEG images.
-   Metadata extraction depends on EXIF information being present.
-   Images without embedded metadata may return limited results.
-   The privacy score is a basic educational assessment.

## Project Information

-   **Project Name:** ImageMetadataAnalyzer
-   **Course:** Principles of Programming Using C
-   **Department:** Cyber Security
-   **Institution:** Dayananda Sagar Academy of Technology & Management

## Contributors

-   Sammit V Kamat
-   Yashwanth R Das
-   Shruthish Madhyasta N
-   Bhuvan N

------------------------------------------------------------------------

Developed as an academic mini-project to explore image metadata, file
processing, and digital privacy using C.
