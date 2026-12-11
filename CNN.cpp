#include <vector>
#include <cmath>
#include <algorithm>
#include <iostream>
#include <random>
#include <string>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <filesystem>

/**This code is not meant to function as a real Convolutional Neural Network would, but show how they are structured
and how they calculate and predict.
A real-world CNN would utlilize a deep learning framework, using tensors as opposed to nested vectors.
To be clear, this can function as a CNN, but it is not optimized for performance and is not suitable for
real-world applications. It is meant to be a learning tool for understanding the basic concepts of CNNs.
THIS WAS CODED FOR EDUCATIONAL PURPOSES ONLY BY A REAL HUMAN BEING. I HAVE NOT USED ANY AI TOOLS TO WRITE 
THIS CODE. I HAVE WRITTEN THIS CODE MYSELF, WITH THE EXCEPTION OF A FEW AUTOCOMPLETED LINES. I do not like
using AI tools to write code, as I believe it is important to understand the underlying concepts and logic behind the code.
Enjoy! (The goofy names are a result of my frustration with the complexity of CNNs in raw C++ and my desire to make the 
code more relatable and less intimidating.)
*/

//The current version trains for pneumonia detection using chest X-rays, but can be modified very easily by changing a few variables.

//Random number generator for initializing weights and biases
std::random_device seed;
std::mt19937 rng(seed());
std::uniform_real_distribution<double> randdouble(-1.0, 1.0);

//Type aliases for better readability (pseudonyms for data storage types)
using Matrix = std::vector<std::vector<double>>;
using Filter = std::vector<Matrix>;
using Filters = std::vector<Filter>;
using Image = std::vector<Matrix>;

//layers after pooling
const int pool_after_conv_slot = 2;
const int second_pool_after_conv_slot = 4;

//learning rate for the training process
double learning_rate = 0.01;

//image color setting (3 for RGB, 1 for grayscale)
int image_color_channels = 1;

//size of the actual scanning matrix (kernel) for the convolution operation
int kernel_size_y = 3;
int kernel_size_x = 3;

//names of classes for classification (e.g., pneumonia vs. normal)
std::vector<std::string> class_names;

//input image dimensions (height and width)
int image_y_dim = 128;
int image_x_dim = 128;

int final_class_number = 2; //number of classes for classification (e.g., pneumonia vs. normal)

//class definition for the Convolutional Neural Network (CNN)
class CNN {
  /**ordinarily, some data would be private, but for the sake of this educational example,
  we will make everything public for easier access and understanding.**/
  public:
  std::vector<Filters> filters;
  
  //bias, input map, temporary map for pooling, and number of kernels per layer initialization
  std::vector<std::vector<double>> biases;
  std::vector<int> number_of_kernels_or_whatever_per_layer = {16, 36, 42, 58, 80, 100};
  std::vector<std::vector<Matrix>> darn_input_maps;
  std::vector<std::vector<Matrix>> temporary_map_for_pooling;
  std::vector<std::vector<double>> class_weighty_things;
  std::vector<double> class_biasy_things;
  std::vector<Matrix> photo_vectors; //input image data

  //inline function for the Rectified Linear Unit (ReLU) activation function for nonlinear transformation
  inline double ReLU (double multipliedValue) {
    return (multipliedValue > 0) ? multipliedValue : 0.0;
  }

  //function to determine which class the input images belong to based on name in training data folder
  void determine_number_of_classes () {
    uint class_number;
    std::cout << "Maximum of twenty classes. Enter the number of classes you wish to use." << std::endl;
    std::cin >> class_number;
    if (class_number > 20) {
      std::cerr << "Error: Maximum of twenty classes allowed." << std::endl;
      return;
    }

    final_class_number = class_number;
    class_names.resize(class_number);

    std::cout << "enter the names of classes, one at a time." << std::endl;
    for (int i = 0; i < class_number; i++) {
      std::cout << "Class " << (i + 1) << ": ";
      std::cin >> class_names[i];
    }
    return;
  }

  int determine_correct_class_index (std::string folder_name) {
    for (int i = 0; i < class_names.size(); i++) {
      if (folder_name == class_names[i]) {
        return i;
      }
    }
    return -1; // Return -1 if the folder name does not match any class
  }

  std::vector<double> softmax (const std::vector<double> &input_vector) {
    if (input_vector.empty()) {
      return {};
    }
    
    std::vector<double> output_vector(input_vector.size());
    double max_value = *std::max_element(input_vector.begin(), input_vector.end());
    double sum_exp = 0.0;
    for (const auto &value : input_vector) {
      sum_exp += std::exp(value - max_value);
    }
    for (int i = 0; i < input_vector.size(); ++i) {
      output_vector[i] = std::exp(input_vector[i] - max_value) / sum_exp;
    }

    return output_vector;
  }

  Image create_vector_to_input_from_this_darn_picturey_thing (std::string filename) {
    cv::Mat decoded = cv::imread(filename, (image_color_channels == 1) ? cv::IMREAD_GRAYSCALE : cv::IMREAD_COLOR);
    if (decoded.empty()) {
      std::cerr << "Error: Could not open or find the image." << std::endl;
      return {};
    }
    cv::resize(decoded, decoded, cv::Size(image_x_dim, image_y_dim));
    //normalizes values to the range [0, 1] for better convergence during training
    decoded.convertTo(decoded, (image_color_channels == 1) ? CV_32FC1 : CV_32FC3, 1.0 / 255.0);
    photo_vectors.assign(image_color_channels, Matrix(image_y_dim, std::vector<double>(image_x_dim, 0.0)));
    for(int y = 0; y < image_y_dim; y++) {
      for (int x = 0; x < image_x_dim; x++) {
        //0: red, 1: green, 2: blue OR grayscale (that means no color)
        if (image_color_channels == 1) {
          float pixel = decoded.at<float>(y, x);
          photo_vectors[0][y][x] = pixel; //grayscale image, only one channel
        }
        
        else {
          cv::Vec3f pixel = decoded.at<cv::Vec3f>(y, x);
          photo_vectors[0][y][x] = pixel[2];
          photo_vectors[1][y][x] = pixel[1];
          photo_vectors[2][y][x] = pixel[0];
        }
      }
    }
    return photo_vectors;
  }
  
  std::vector<double> classify (const std::vector<Matrix> &input_maps, const std::vector<std::vector<double>>& class_weights, const std::vector<double>& class_biases, std::vector<double> &features) {
    if (input_maps.empty()) {
      return {};
    }
    
    features.assign(input_maps.size(), 0.0);
    std::vector<double> output_vector(final_class_number, 0.0);

    for (int map_count = 0; map_count < input_maps.size(); map_count++) {
      double sum = 0.0;
      for(int row = 0; row < input_maps[map_count].size(); row++) {
        for (int col = 0; col < input_maps[map_count][row].size(); col++) {
          sum += input_maps[map_count][row][col];
        }
      }
      features[map_count] = sum/(input_maps[map_count].size() * input_maps[map_count][0].size());
    }
    
    for (int class_index = 0; class_index < final_class_number; class_index++) {
      double class_sum = class_biases[class_index];
      for (int averaged_map = 0; averaged_map < features.size(); averaged_map++) {
        class_sum += class_weights[class_index][averaged_map] * features[averaged_map];
      }
      output_vector[class_index] = class_sum;
    }

    
    return softmax(output_vector);
  }

  //main function for performing convolution operation with kernels (filters) on input maps
  Image multiplyKernels (int layer_number, const Filters &thingamabob, const Image &input_maps, const std::vector<std::vector<double>> &biases) {
    if (input_maps.empty() || thingamabob.empty()) {
      return {};
    }
    else {
      //for(int layer_number = 0; layer_number < thingamabob.size(); layer_number++) {
        for (int no_of_filter = 0; no_of_filter < thingamabob/**[layer_number]**/.size(); no_of_filter++) {
          int output_width = input_maps[0][0].size() - kernel_size_x + 1;
          int output_height = input_maps[0].size() - kernel_size_y + 1;
          for (int pixel_y = 0; pixel_y < output_height; pixel_y++) {
            for (int pixel_x = 0; pixel_x < output_width; pixel_x++) {
              double sum = biases[layer_number][no_of_filter];
              for (int no_of_channel = 0; no_of_channel < thingamabob[no_of_filter].size(); no_of_channel++) {
                for (int row = 0; row < kernel_size_y; row++) {
                  for (int col = 0; col < kernel_size_x; col++) {
                    
                    sum += thingamabob[no_of_filter][no_of_channel][row][col] * input_maps[no_of_channel][pixel_y + row][pixel_x + col];
                  } //work on putting the darn thing in the matrix
                }
              }
              sum = ReLU(sum);
              
              if (layer_number + 1 == second_pool_after_conv_slot) {
                temporary_map_for_pooling[1][no_of_filter][pixel_y][pixel_x] = sum;
              } else if (layer_number + 1 == pool_after_conv_slot) {
                temporary_map_for_pooling[0][no_of_filter][pixel_y][pixel_x] = sum;
              } else {
                darn_input_maps[layer_number + 1][no_of_filter][pixel_y][pixel_x] = sum;
              }
            }
          }
        }
      //}
        return darn_input_maps[layer_number + 1];
    }    
  }

  //please excuse the name of this function, I was frustrated when I wrote it and wanted to express my feelings about the pooling operation.
  std::vector<Matrix> max_pool_this_darn_thing (int layer_number, const std::vector<std::vector<Matrix>> &input_maps) {
    if (input_maps.empty()) {
      return {};
    }
    else {
      int output_width = input_maps[layer_number][0][0].size() / 2;
      int output_height = input_maps[layer_number][0].size() / 2;
      std::vector<std::vector<Matrix>> pooled_maps = input_maps;
      for (int no_of_filter = 0; no_of_filter < input_maps[layer_number].size(); no_of_filter++) {
        pooled_maps[layer_number][no_of_filter].resize(output_height);
        for (int row = 0; row < output_height; row++) {
          pooled_maps[layer_number][no_of_filter][row].resize(output_width);
          for (int col = 0; col < output_width; col++) {
            double max_val = input_maps[layer_number][no_of_filter][row * 2][col * 2];
            max_val = std::max(max_val, input_maps[layer_number][no_of_filter][row * 2][col * 2 + 1]);
            max_val = std::max(max_val, input_maps[layer_number][no_of_filter][row * 2 + 1][col * 2]);
            max_val = std::max(max_val, input_maps[layer_number][no_of_filter][row * 2 + 1][col * 2 + 1]);
            pooled_maps[layer_number][no_of_filter][row][col] = max_val;
          }
        }
      }
      return pooled_maps[layer_number];
    }
  }

  bool save_weights_and_biases_to_file(const std::string &filename) {
    std::ofstream file(filename);
    if (!file) {
      return false;
    }

    file << std::setprecision(17); // Set precision for floating-point numbers

    for (int layer = 0; layer < number_of_kernels_or_whatever_per_layer.size(); layer++) {
      for (int num_filter = 0; num_filter < number_of_kernels_or_whatever_per_layer[layer]; num_filter++) {
        if (!(file << biases[layer][num_filter] << "\n")) {
          return false;
        }
      }
    }

    for (int ft = 0; ft < number_of_kernels_or_whatever_per_layer.size(); ft++) {
       for (int number_of_filters = 0; number_of_filters < number_of_kernels_or_whatever_per_layer[ft]; number_of_filters++) {
         for (int num_of_input_maps_per_filter_aka_channels = 0; num_of_input_maps_per_filter_aka_channels < ((ft == 0) ? image_color_channels : number_of_kernels_or_whatever_per_layer[ft - 1]); num_of_input_maps_per_filter_aka_channels++) {
           for (int row = 0; row < kernel_size_x; row++) {
            for (int col = 0; col < kernel_size_y; col++) {
               if (!(file << filters[ft][number_of_filters][num_of_input_maps_per_filter_aka_channels][row][col] << "\n")) {
                 return false;
               }
             }
           }
         }
      }
    }

    for (int class_index = 0; class_index < final_class_number; class_index++) {
      if (!(file << class_biasy_things[class_index] << "\n")) {
        return false;
      }
      for (int feature_index = 0; feature_index < darn_input_maps.back().size(); feature_index++) {
        if (!(file << class_weighty_things[class_index][feature_index] << "\n")) {
          return false;
        }
      }
    }
    return true;
  }

  //function to load weights and biases from a file as opposed to random initialization, for testing and evaluation purposes
  bool load_weights_and_biases_from_file(const std::string &filename) {
    std::ifstream file(filename);
     if (!file) {
      return false;
    }
    
    biases.resize(number_of_kernels_or_whatever_per_layer.size());
    for (int layer = 0; layer < number_of_kernels_or_whatever_per_layer.size(); layer++) {
      biases[layer].resize(number_of_kernels_or_whatever_per_layer[layer]);
      for (int num_filter = 0; num_filter < number_of_kernels_or_whatever_per_layer[layer]; num_filter++) {
        if (!(file >> biases[layer][num_filter])) {
          return false;
        }
      }
    }

    filters.resize(number_of_kernels_or_whatever_per_layer.size());
    for (int ft = 0; ft < number_of_kernels_or_whatever_per_layer.size(); ft++) {
       filters[ft].resize(number_of_kernels_or_whatever_per_layer[ft]);
       for (int number_of_filters = 0; number_of_filters < number_of_kernels_or_whatever_per_layer[ft]; number_of_filters++) {
         filters[ft][number_of_filters].resize((ft == 0) ? image_color_channels : number_of_kernels_or_whatever_per_layer[ft - 1]);
         for (int num_of_input_maps_per_filter_aka_channels = 0; num_of_input_maps_per_filter_aka_channels < ((ft == 0) ? image_color_channels : number_of_kernels_or_whatever_per_layer[ft - 1]); num_of_input_maps_per_filter_aka_channels++) {
           filters[ft][number_of_filters][num_of_input_maps_per_filter_aka_channels].resize(kernel_size_x);
           for (int row = 0; row < kernel_size_x; row++) {
             filters[ft][number_of_filters][num_of_input_maps_per_filter_aka_channels][row].resize(kernel_size_y);
            for (int col = 0; col < kernel_size_y; col++) {
               if (!(file >> filters[ft][number_of_filters][num_of_input_maps_per_filter_aka_channels][row][col])) {
                 return false;
               }
             }
           }
         }
      }
    }

    class_weighty_things.resize(final_class_number);
    class_biasy_things.resize(final_class_number);
    for (int class_index = 0; class_index < final_class_number; class_index++) {
      class_weighty_things[class_index].resize(darn_input_maps.back().size());

      if (!(file >> class_biasy_things[class_index])) {
        return false;
      }

      for (int feature_index = 0; feature_index < darn_input_maps.back().size(); feature_index++) {
        if (!(file >> class_weighty_things[class_index][feature_index])) {
          return false;
        }
      }
    }

    return true;
  }

  double classifier_train_one_thingamabob (std::vector<double> &features, CNN &cnn, int correct_class_index) {
    std::vector<int> target;
    target.resize(final_class_number, 0);
    target[correct_class_index] = 1;

    std::vector<double> probabilities = cnn.classify(cnn.darn_input_maps.back(), cnn.class_weighty_things, cnn.class_biasy_things, features);

    std::vector<double> error;
    error.resize(final_class_number);
    for (int i = 0; i< final_class_number; i++) {
      error[i] = probabilities[i] - target[i];
    }


    double loss = 0;
    loss = -std::log(probabilities[correct_class_index]);

    for (int class_index = 0; class_index < final_class_number; class_index++) {
      class_biasy_things[class_index] -= learning_rate * error[class_index];
      for (int feature_index = 0; feature_index < features.size(); feature_index++) {
        double weight_gradient = error[class_index] * features[feature_index];
        class_weighty_things[class_index][feature_index] -= weight_gradient * learning_rate;
      }
    }

    return loss;
  }

  //constructor for the CNN class, initializing filters, biases, input maps, and temporary maps for pooling
  CNN () {
    filters.resize(number_of_kernels_or_whatever_per_layer.size());
    biases.resize(number_of_kernels_or_whatever_per_layer.size());
    darn_input_maps.resize(number_of_kernels_or_whatever_per_layer.size() + 1);
    temporary_map_for_pooling.resize(2);
    for (int layer = 0; layer < 2; layer++) {
      temporary_map_for_pooling[layer].resize(number_of_kernels_or_whatever_per_layer[(layer == 1) ? second_pool_after_conv_slot - 1 : pool_after_conv_slot - 1]);
      for (int filter = 0; filter < temporary_map_for_pooling[layer].size(); filter++) {
        temporary_map_for_pooling[layer][filter].resize((layer == 0) ? 124 : 58);
        for (int row = 0; row < temporary_map_for_pooling[layer][filter].size(); row++) {
          temporary_map_for_pooling[layer][filter][row].resize((layer == 0) ? 124 : 58);
          for (int col = 0; col < temporary_map_for_pooling[layer][filter][row].size(); col++) {
            temporary_map_for_pooling[layer][filter][row][col] = 0.0;
          }
        }
      }
    }

    //input map sizing
    int dimension;
    for (int layer = 0; layer < number_of_kernels_or_whatever_per_layer.size() + 1; layer++) {
      darn_input_maps[layer].resize((layer == 0) ? image_color_channels : number_of_kernels_or_whatever_per_layer[layer - 1]);
      switch (layer) {
        case 0:
          dimension = image_x_dim;
          break;
        case pool_after_conv_slot:
          dimension = (darn_input_maps[layer - 1][0].size() - kernel_size_x + 1) / 2;
          break;
        case second_pool_after_conv_slot:
          dimension = (darn_input_maps[layer - 1][0].size() - kernel_size_x + 1) / 2;
          break;
        default:
          dimension = darn_input_maps[layer - 1][0].size() - kernel_size_x + 1;
          break;
      }
      for (int filter = 0; filter < (layer == 0 ? image_color_channels : number_of_kernels_or_whatever_per_layer[layer - 1]); filter++) {
        darn_input_maps[layer][filter].resize(dimension);
        for (int row = 0; row < dimension; row++) {
          darn_input_maps[layer][filter][row].resize(dimension);
          for (int col = 0; col < dimension; col++) {
            darn_input_maps[layer][filter][row][col] = 0.0;
          }
        }
      }
    }

    //bias sizing
    for (int layer = 0; layer < number_of_kernels_or_whatever_per_layer.size(); layer++) {
      biases[layer].resize(number_of_kernels_or_whatever_per_layer[layer]);
      for (int num_filter = 0; num_filter < number_of_kernels_or_whatever_per_layer[layer]; num_filter++) {
        biases[layer][num_filter] = 0.0;
      }
    }
    
    //random initialization of weights
    for (int ft = 0; ft <  number_of_kernels_or_whatever_per_layer.size(); ft++) {
      filters[ft].resize(number_of_kernels_or_whatever_per_layer[ft]);
      int fan_in = (ft == 0) ? image_color_channels * kernel_size_x * kernel_size_y : number_of_kernels_or_whatever_per_layer[ft - 1] * kernel_size_x * kernel_size_y;
      for (int number_of_filters = 0; number_of_filters < number_of_kernels_or_whatever_per_layer[ft]; number_of_filters++) {
        filters[ft][number_of_filters].resize((ft == 0) ? image_color_channels : number_of_kernels_or_whatever_per_layer[ft - 1]);
        for (int num_of_input_maps_per_filter_aka_channels = 0; num_of_input_maps_per_filter_aka_channels < ((ft == 0) ? image_color_channels : number_of_kernels_or_whatever_per_layer[ft - 1]); num_of_input_maps_per_filter_aka_channels++) {
          filters[ft][number_of_filters][num_of_input_maps_per_filter_aka_channels].resize(kernel_size_x);
          for (int row = 0; row < kernel_size_x; row++){
            filters[ft][number_of_filters][num_of_input_maps_per_filter_aka_channels][row].resize(kernel_size_y);
            for (int col = 0; col < kernel_size_y; col++) {
              filters[ft][number_of_filters][num_of_input_maps_per_filter_aka_channels][row][col] = randdouble(rng) * sqrt(6.0 / fan_in);
            }
          }
        }
      }
    }
    //HERE
    //random initialization of classifier weights and biases
    
    class_weighty_things.resize(final_class_number);
    class_biasy_things.resize(final_class_number);

    for (int class_index = 0; class_index < final_class_number; class_index++) {
      class_weighty_things[class_index].resize(darn_input_maps.back().size());
      class_biasy_things[class_index] = 0.0;
      for (int feature_index = 0; feature_index < darn_input_maps.back().size(); feature_index++) {
        class_weighty_things[class_index][feature_index] = randdouble(rng) * sqrt(6.0 / (final_class_number + number_of_kernels_or_whatever_per_layer.back()));
      }
    }

  }
};

//finally, the main function to run the CNN
int main() {
  CNN cnn;
  std::vector<double> features;

  cnn.determine_number_of_classes();

  std::string train;
  std::cout << "Do you want to train SlothNet-V1.0 on generated weights or use pre-generated weights? (Enter 'train' or 'use'): ";
  std::getline(std::cin, train);

  if (train == "use") {
    std::string weights_file;
    std::cout << "Enter the path to the weights and biases file: ";
    std::getline(std::cin, weights_file);
    if (!cnn.load_weights_and_biases_from_file(weights_file)) {
      std::cerr << "Error: Could not load weights and biases from the file." << std::endl;
      return 1;
    }
  }

  //input image file path
  std::string filename;
  std::cout << "Enter the path to the image file; if it is a folder, type 'folder.' (must be jpg): ";
  std::getline(std::cin, filename);
  if (filename != "folder") {
    cnn.photo_vectors = cnn.create_vector_to_input_from_this_darn_picturey_thing(filename);
    if (cnn.photo_vectors.empty()) {
      std::cerr << "Error: Could not process the image. It may be empty." << std::endl;
      return 1;
    }
  

    for (int layer = 0; layer < cnn.filters.size(); layer++) {
      cnn.multiplyKernels(layer, cnn.filters[layer], (layer == 0) ? cnn.photo_vectors : cnn.darn_input_maps[layer], cnn.biases);
      if (layer == pool_after_conv_slot - 1 || layer == second_pool_after_conv_slot - 1) {
        cnn.darn_input_maps[layer + 1] = cnn.max_pool_this_darn_thing(((layer == 1) ? 0 :  1), cnn.temporary_map_for_pooling);
      }
    }
  
    std::vector<double> predictions = cnn.classify(cnn.darn_input_maps.back(), cnn.class_weighty_things, cnn.class_biasy_things, features);
    double probability_best = *max_element(predictions.begin(), predictions.end());;
    
    if (probability_best < 0.6) {
      std::cout << "The CNN is not confident in its prediction." << std::endl;
    }

    std::string predicted = *max_element(class_names.begin(), class_names.end());
    std::cout << "Predicted class: " << predicted << std::endl;
    

    if (train == "train") {
      std::string correct_class_str;
      std::cout << "Enter the correct class index (0 to " << final_class_number - 1 << "): ";
      std::getline(std::cin, correct_class_str);
      int correct_class_index = std::stoi(correct_class_str);

      double loss = cnn.classifier_train_one_thingamabob(features, cnn, correct_class_index);
      std::cout << "Training completed. Loss: " << loss << std::endl;

      std::string weights_file;
      std::cout << "Enter the path to save the weights and biases file: ";
      std::getline(std::cin, weights_file);
      if (!cnn.save_weights_and_biases_to_file(weights_file)) {
        std::cerr << "Error: Could not save weights and biases to the file; check file path and format, etc." << std::endl;
        return 1;
      }
    }
    
  }

  if (filename == "folder") {
    std::string folder_path;
    std::cout << "Enter the path to the folder containing images: ";
    std::getline(std::cin, folder_path);
    //TODO: Implement folder processing logic here

    std::string use_or_generate;
    std::cout << "Do you want to use existing weights and biases or generate new ones? (use/generate): ";
    std::getline(std::cin, use_or_generate);
    std::string weights_file;
    
    // Load weights and biases before processing each image
    if (use_or_generate == "use") {

      std::cout << "The number of final classes is: " << final_class_number << ". Please make sure the data matches this number, and is only JPG." << std::endl;

      std::cout << "Enter the path to the weights and biases file; make sure it's txt: ";
      std::getline(std::cin, weights_file);

      if (!cnn.load_weights_and_biases_from_file(weights_file)) {
        std::cerr << "Error: Could not load weights and biases from the file." << std::endl;
        return 1;
      }
    }
  
    if (use_or_generate == "generate") {
      std::cout << "Generating new weights and biases." << std::endl;
    }

    std::string mode;
    std::cout << "Train, test, or evaluate? (train/test/val): ";
    std::getline(std::cin, mode);

    std::string image_number;
    std::cout << "Enter the number of images to process (or type 'all' to process all images): ";
    std::getline(std::cin, image_number);

    std::cout << "Okay. I'll go work now." << std::endl;

    std::vector<double> losses;
    int counter = 0; // Counter for the number of files processed
    for (const auto &entry : std::filesystem::recursive_directory_iterator(folder_path)) {
      if (!entry.is_regular_file()) {
        continue; // Skip non-regular files
      }
      if (entry.is_regular_file()) {
        const auto &file_path = entry.path();
        if (file_path.extension() == ".jpg" || file_path.extension() == ".jpeg" || file_path.extension() == ".png") {         
          if (mode != file_path.parent_path().parent_path().filename().string()) {
            continue; // Skip files not in the specified mode folder
          }
          
          std::vector<double> features;
          std::string file_name = file_path.string();
          cnn.photo_vectors = cnn.create_vector_to_input_from_this_darn_picturey_thing(file_name);
          if (cnn.photo_vectors.empty()) {
            std::cerr << "Error: Could not process the image: " << file_name << std::endl;
            continue;
          }
          for (int layer = 0; layer < cnn.filters.size(); layer++) {
            cnn.multiplyKernels(layer, cnn.filters[layer], (layer == 0) ? cnn.photo_vectors : cnn.darn_input_maps[layer], cnn.biases);
            if (layer == pool_after_conv_slot - 1 || layer == second_pool_after_conv_slot - 1) {
              cnn.darn_input_maps[layer + 1] = cnn.max_pool_this_darn_thing(((layer == 1) ? 0 :  1), cnn.temporary_map_for_pooling);
            }
          }

          std::vector<double> predictions = cnn.classify(cnn.darn_input_maps.back(), cnn.class_weighty_things, cnn.class_biasy_things, features);
          int correct_class_index = -1; // Initialize with an invalid index
          correct_class_index = cnn.determine_correct_class_index(file_path.parent_path().filename().string());
          
          if (correct_class_index == -1) {
            std::cerr << "Error: Unknown class for image: " << file_name << std::endl;
            continue; // Skip this image if the class is unknown
          }

          if (mode == "train") {
            double loss = cnn.classifier_train_one_thingamabob(features, cnn, correct_class_index);
            losses.push_back(loss);
          }

          counter++;
          std::cout << "\r\033[2K" << "Processed image " << counter << std::flush;
          if (image_number != "all" && counter >= std::stoi(image_number)) {
            std::cout << std::endl; // Move to the next line after processing the specified number of images
            std::cout << "Processed " << counter << "files. No apparent errors." <<std::endl;
            break; // Stop processing if the specified number of images has been reached
          }
        }
      }
    }
    
    if (use_or_generate == "generate") {
      std::string save_weights_file;
      std::cout << "Enter the path to save the generated weights and biases. Or type 'no save' to not save." << std::endl;
      std::getline(std::cin, save_weights_file);

      if (save_weights_file != "no save") {
        if (!cnn.save_weights_and_biases_to_file(save_weights_file)) {
          std::cerr << "Error: Could not save weights and biases to the file." << std::endl;
        }
      }
    }

    // Save weights and biases after each training step
    if (use_or_generate == "use") {
      if (!cnn.save_weights_and_biases_to_file(weights_file)) {
        std::cerr << "Error: Could not save weights and biases to the file." << std::endl;
      }
    }
    
    std::cout << "Loss: ";
    for (int i = 0; i < losses.size(); ++i) {
      std::cout << losses[i] << " ";
    }
    std::cout << std::endl;
  }
  
  return 0;
}
