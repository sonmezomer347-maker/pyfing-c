#include <opencv2/opencv.hpp>
#include <iostream>
#include <vector>
#include <algorithm>
#include <cmath>
#include <string>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

using namespace cv;
using namespace std;

// GMFS parameters
constexpr double SIGMA = 13.0 / 3.0;
constexpr double PERCENTILE = 95.0;
constexpr double THRESHOLD = 0.2;
constexpr int CLOSING_COUNT = 6;
constexpr int OPENING_COUNT = 12;

// Calculate percentile
double percentile(const Mat& image, double p)
{
    vector<float> values;

    for (int y = 0; y < image.rows; y++)
    {
        const float* row = image.ptr<float>(y);
        values.insert(values.end(), row, row + image.cols);
    }

    sort(values.begin(), values.end());

    double index = (values.size() - 1) * p / 100.0;

    size_t low = static_cast<size_t>(floor(index));
    size_t high = static_cast<size_t>(ceil(index));

    return values[low] +
           (index - low) *
           (values[high] - values[low]);
}

// Keep largest connected component
void largestComponent(Mat& mask)
{
    Mat labels, stats, centroids;

    int count = connectedComponentsWithStats(
        mask, labels, stats, centroids);

    if (count <= 1)
        return;

    int largest = 1;

    for (int i = 2; i < count; i++)
    {
        if (stats.at<int>(i, CC_STAT_AREA) >
            stats.at<int>(largest, CC_STAT_AREA))
        {
            largest = i;
        }
    }

    mask = (labels == largest);
}

// Fill internal holes
void fillHoles(Mat& mask)
{
    Mat inverse, labels, stats, centroids;

    bitwise_not(mask, inverse);

    int count = connectedComponentsWithStats(
        inverse, labels, stats, centroids);

    for (int i = 1; i < count; i++)
    {
        int x = stats.at<int>(i, CC_STAT_LEFT);
        int y = stats.at<int>(i, CC_STAT_TOP);
        int w = stats.at<int>(i, CC_STAT_WIDTH);
        int h = stats.at<int>(i, CC_STAT_HEIGHT);

        if (x > 0 && y > 0 &&
            x + w < mask.cols - 1 &&
            y + h < mask.rows - 1)
        {
            mask.setTo(255, labels == i);
        }
    }
}

// GMFS segmentation
Mat fingerprint_segmentation(const Mat& image)
{
    Mat gx, gy, fx, fy;
    Mat magnitudeImage, average, mask;

    spatialGradient(image, gx, gy);

    gx.convertTo(fx, CV_32F);
    gy.convertTo(fy, CV_32F);

    magnitude(fx, fy, magnitudeImage);

    int size = static_cast<int>(
        ceil(3 * SIGMA)) * 2 + 1;

    GaussianBlur(
        magnitudeImage,
        average,
        Size(size, size),
        SIGMA
    );

    double thresholdValue =
        percentile(magnitudeImage, PERCENTILE)
        * THRESHOLD;

    threshold(
        average, mask,
        thresholdValue, 255,
        THRESH_BINARY
    );

    mask.convertTo(mask, CV_8U);

    Mat kernel = getStructuringElement(
        MORPH_ELLIPSE, Size(3, 3));

    morphologyEx(
        mask, mask, MORPH_CLOSE,
        kernel, Point(-1, -1),
        CLOSING_COUNT
    );

    largestComponent(mask);

    fillHoles(mask);

    morphologyEx(
        mask, mask, MORPH_OPEN,
        kernel, Point(-1, -1),
        OPENING_COUNT,
        BORDER_CONSTANT, Scalar(0)
    );

    largestComponent(mask);

    return mask;
}

int main(int argc, char* argv[])
{
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif

    int width = 0;
    int height = 0;

    try
    {
        for (int i = 1; i < argc; i++)
        {
            string arg = argv[i];

            if (i + 1 >= argc)
                throw runtime_error("Missing argument");

            if (arg == "--width" || arg == "-w")
                width = stoi(argv[++i]);

            else if (arg == "--height" || arg == "-h")
                height = stoi(argv[++i]);

            else
                throw runtime_error("Unknown argument");
        }

        if (width <= 0 || height <= 0)
            throw runtime_error("Invalid image dimensions");

        Mat image(height, width, CV_8UC1);

        streamsize bytes =
            static_cast<streamsize>(image.total());

        cin.read(
            reinterpret_cast<char*>(image.data),
            bytes
        );

        if (cin.gcount() != bytes)
            throw runtime_error("Invalid RAW input size");

        Mat mask = fingerprint_segmentation(image);

        cout.write(
            reinterpret_cast<const char*>(mask.data),
            bytes
        );

        return cout ? 0 : 1;
    }
    catch (const exception& e)
    {
        cerr << e.what() << endl;
        return 1;
    }
}
