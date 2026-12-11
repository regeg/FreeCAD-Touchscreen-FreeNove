from importlib.util import module_from_spec, spec_from_file_location
from pathlib import Path

import FreeCAD as App
from PySide import QtCore

controller_path = Path(App.getUserAppDataDir()) / "Mod" / "TouchscreenController" / "controller.py"
spec = spec_from_file_location("freecad_touchscreen_controller", controller_path)
controller = module_from_spec(spec)
spec.loader.exec_module(controller)

QtCore.QTimer.singleShot(0, controller.start)
