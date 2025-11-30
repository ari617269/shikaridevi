gcc -c ./src/glad.c -I./includes -I./include/glads -I./includes/KHR -o glad

# g++ -std=c++17 ./src/Object.cpp -I./includes -I./includes/boost -I./includes/svgpp -I./includes/mapbox -o object

g++ -std=c++17 ./src/main.cpp ./src/Object.cpp ./glad \
    ./libs/libglfw3.a \
    -I./includes \
    -I./includes/stbef \
    -I./includes/glad \
    -I./includes/glfw \
    -I./includes/boost \
    -I./includes/svgpp \
    -I./includes/mapbox \
    -framework Cocoa -framework OpenGL -framework IOKit -framework CoreVideo \
    -o main

./main