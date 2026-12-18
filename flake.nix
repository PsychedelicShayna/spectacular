{
  description = "Spectacular, a screenshot and annotation tool forked from KDE Spectacle";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
    kollage = {
      url = "github:PsychedelicShayna/kollage";
      inputs.nixpkgs.follows = "nixpkgs";
    };
  };

  outputs =
    {
      self,
      nixpkgs,
      kollage,
    }:
    let
      system = "x86_64-linux";
      pkgs = nixpkgs.legacyPackages.${system};
      kde = pkgs.kdePackages;
      spectacular = pkgs.stdenv.mkDerivation {
        pname = "spectacular";
        version = "6.7.80-${self.shortRev or self.dirtyShortRev or "unknown"}";
        # `path:` inputs copy the whole working tree; leave out local build, package and
        # Nix outputs so a stale build/CMakeCache.txt cannot break the configure step.
        src = pkgs.lib.cleanSourceWith {
          src = pkgs.lib.cleanSource self;
          filter =
            path: _type:
            let
              top = builtins.head (pkgs.lib.splitString "/" (pkgs.lib.removePrefix "${toString self}/" (toString path)));
            in
            !(pkgs.lib.hasPrefix "build" top || pkgs.lib.hasPrefix "result" top || top == "dist" || top == "pkg");
        };

        nativeBuildInputs = [
          pkgs.cmake
          pkgs.ninja
          pkgs.pkg-config
          kde.extra-cmake-modules
          kde.kdoctools
          kde.wrapQtAppsHook
        ];
        buildInputs = [
          kollage.packages.${system}.default
          kde.qtbase
          kde.qtdeclarative
          kde.qtmultimedia
          # WebP and TIFF images, which Open and Insert Image offer.
          kde.qtimageformats
          kde.qtwayland
          kde.kconfig
          kde.kcoreaddons
          kde.kcrash
          kde.kdbusaddons
          kde.kglobalaccel
          kde.kguiaddons
          kde.ki18n
          kde.kio
          kde.kirigami
          kde.knotifications
          kde.kpipewire
          kde.kstatusnotifieritem
          kde.kwidgetsaddons
          kde.kwindowsystem
          kde.kxmlgui
          kde.layer-shell-qt
          kde.plasma-wayland-protocols
          kde.prison
          kde.purpose
          pkgs.libx11
          pkgs.libxcb
          pkgs.libxcb-cursor
          pkgs.libxcb-image
          pkgs.libxcb-util
          pkgs.tesseract
          pkgs.wayland
        ];

        meta = {
          description = "Screenshot and annotation tool (fork of KDE Spectacle)";
          homepage = "https://github.com/PsychedelicShayna/spectacular";
          license = pkgs.lib.licenses.gpl2Plus;
          mainProgram = "spectacular";
          platforms = [ system ];
        };
      };
    in
    {
      packages.${system}.default = spectacular;
      apps.${system}.default = {
        type = "app";
        program = "${spectacular}/bin/spectacular";
      };
    };
}
