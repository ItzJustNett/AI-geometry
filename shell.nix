{ pkgs ? import <nixpkgs> {} }:

pkgs.mkShell {
  buildInputs = with pkgs; [
    qt6.qtbase
    qt6.wrapQtAppsHook
    cmake
    gcc
    gnumake
    whisper-cpp
  ];

  shellHook = ''
    echo "Qt6 development environment loaded with Whisper.cpp"
    echo "CMake build: cmake -B build && cmake --build build"
    echo "qmake build: qmake6 && make"
  '';
}