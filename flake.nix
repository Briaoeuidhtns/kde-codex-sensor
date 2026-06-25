{
  description = "KDE System Monitor sensor source for Codex quota usage";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
  };

  outputs = { self, nixpkgs }:
    let
      systems = [ "x86_64-linux" "aarch64-linux" ];
      forAllSystems = nixpkgs.lib.genAttrs systems;
    in {
      packages = forAllSystems (system:
        let
          pkgs = import nixpkgs { inherit system; };
          kde = pkgs.kdePackages;
        in {
          default = self.packages.${system}.kde-ai-usage;

          kde-ai-usage = pkgs.stdenv.mkDerivation {
            pname = "kde-ai-usage";
            version = "0.1.0";
            src = ./.;

            nativeBuildInputs = [
              pkgs.cmake
              pkgs.ninja
              pkgs.pkg-config
              kde.extra-cmake-modules
            ];

            buildInputs = [
              kde.qtbase
              kde.qttools
              kde.kcoreaddons
              kde.ki18n
              kde.kconfig
              kde.libksysguard
              kde.ksystemstats
            ];

            dontWrapQtApps = true;
          };
        });

      devShells = forAllSystems (system:
        let
          pkgs = import nixpkgs { inherit system; };
          kde = pkgs.kdePackages;
        in {
          default = pkgs.mkShell {
            packages = [
              pkgs.cmake
              pkgs.ninja
              pkgs.pkg-config
              pkgs.clang-tools
              kde.extra-cmake-modules
              kde.qtbase
              kde.qttools
              kde.kcoreaddons
              kde.ki18n
              kde.kconfig
              kde.libksysguard
              kde.ksystemstats
            ];
          };
        });
    };
}
