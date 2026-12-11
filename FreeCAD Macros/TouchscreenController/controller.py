# FreeCAD Touchscreen v1.0
import ctypes
import re
import time
import winreg
from ctypes import wintypes

import FreeCAD as App
import FreeCADGui as Gui

try:
    from PySide6 import QtCore, QtGui, QtWidgets
except ImportError:
    from PySide2 import QtCore, QtGui, QtWidgets


class SerialSettings(ctypes.Structure):
    _fields_ = [
        ("length", wintypes.DWORD),
        ("baud_rate", wintypes.DWORD),
        ("flags", wintypes.DWORD),
        ("reserved", wintypes.WORD),
        ("xon_limit", wintypes.WORD),
        ("xoff_limit", wintypes.WORD),
        ("byte_size", wintypes.BYTE),
        ("parity", wintypes.BYTE),
        ("stop_bits", wintypes.BYTE),
        ("special_characters", ctypes.c_char * 5),
        ("reserved1", wintypes.WORD),
    ]


class SerialTimeouts(ctypes.Structure):
    _fields_ = [
        (name, wintypes.DWORD)
        for name in ("interval", "read_multiplier", "read_constant",
                     "write_multiplier", "write_constant")
    ]


kernel = ctypes.WinDLL("kernel32", use_last_error=True)
kernel.CreateFileW.argtypes = (
    wintypes.LPCWSTR, wintypes.DWORD, wintypes.DWORD, ctypes.c_void_p,
    wintypes.DWORD, wintypes.DWORD, wintypes.HANDLE,
)
kernel.CreateFileW.restype = wintypes.HANDLE
kernel.CloseHandle.argtypes = (wintypes.HANDLE,)
kernel.SetCommState.argtypes = (wintypes.HANDLE, ctypes.POINTER(SerialSettings))
kernel.SetCommTimeouts.argtypes = (wintypes.HANDLE, ctypes.POINTER(SerialTimeouts))
kernel.ReadFile.argtypes = (
    wintypes.HANDLE, ctypes.c_void_p, wintypes.DWORD,
    ctypes.POINTER(wintypes.DWORD), ctypes.c_void_p,
)
kernel.WriteFile.argtypes = kernel.ReadFile.argtypes


def list_ports():
    try:
        with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r"HARDWARE\DEVICEMAP\SERIALCOMM") as key:
            count = winreg.QueryInfoKey(key)[1]
            return sorted({winreg.EnumValue(key, index)[1] for index in range(count)})
    except FileNotFoundError:
        return []


def open_port(name):
    device_path = "\\\\.\\" + name
    handle = kernel.CreateFileW(device_path, 0xC0000000, 0, None, 3, 0, None)
    if handle == ctypes.c_void_p(-1).value:
        raise ctypes.WinError(ctypes.get_last_error())

    settings = SerialSettings()
    settings.length = ctypes.sizeof(settings)
    settings.baud_rate = 115200
    settings.flags = 0x11  # Binary mode and DTR enabled, with flow control disabled.
    settings.byte_size = 8
    settings.special_characters = b"\x11\x13"
    timeouts = SerialTimeouts(interval=0xFFFFFFFF, write_constant=50)
    if not kernel.SetCommState(handle, ctypes.byref(settings)) or not kernel.SetCommTimeouts(
        handle, ctypes.byref(timeouts)
    ):
        error = ctypes.WinError(ctypes.get_last_error())
        kernel.CloseHandle(handle)
        raise error
    return handle


COMMANDS = {
    'PartDesign_AdditiveLoft': ('PartDesign_AdditiveLoft',),
    'PartDesign_AdditivePipe': ('PartDesign_AdditivePipe',),
    'PartDesign_Chamfer': ('PartDesign_Chamfer',),
    'PartDesign_Fillet': ('PartDesign_Fillet',),
    'PartDesign_Groove': ('PartDesign_Groove',),
    'PartDesign_Hole': ('PartDesign_Hole',),
    'PartDesign_LinearPattern': ('PartDesign_LinearPattern',),
    'PartDesign_Mirrored': ('PartDesign_Mirrored',),
    'PartDesign_MultiTransform': ('PartDesign_MultiTransform',),
    'PartDesign_NewSketch': ('PartDesign_NewSketch',),
    'PartDesign_Pad': ('PartDesign_Pad',),
    'PartDesign_Pocket': ('PartDesign_Pocket',),
    'PartDesign_Revolution': ('PartDesign_Revolution',),
    'PartDesign_SubtractiveLoft': ('PartDesign_SubtractiveLoft',),
    'PartDesign_SubtractivePipe': ('PartDesign_SubtractivePipe',),
    'PartDesign_Thickness': ('PartDesign_Thickness',),
    'Sketcher_ConstrainAngle': ('Sketcher_ConstrainAngle',),
    'Sketcher_ConstrainDiameter': ('Sketcher_ConstrainDiameter',),
    'Sketcher_ConstrainDistance': ('Sketcher_ConstrainDistance',),
    'Sketcher_ConstrainEqual': ('Sketcher_ConstrainEqual',),
    'Sketcher_ConstrainHorVer': ('Sketcher_ConstrainHorVer',),
    'Sketcher_ConstrainParallel': ('Sketcher_ConstrainParallel',),
    'Sketcher_ConstrainPerpendicular': ('Sketcher_ConstrainPerpendicular',),
    'Sketcher_ConstrainRadius': ('Sketcher_ConstrainRadius',),
    'Sketcher_ConstrainSymmetric': ('Sketcher_ConstrainSymmetric',),
    'Sketcher_ConstrainTangent': ('Sketcher_ConstrainTangent',),
    'Sketcher_Create3PointArc': ('Sketcher_Create3PointArc',),
    'Sketcher_Create3PointCircle': ('Sketcher_Create3PointCircle',),
    'Sketcher_CreateArc': ('Sketcher_CreateArc',),
    'Sketcher_CreateChamfer': ('Sketcher_CreateChamfer', 'Sketcher_Chamfer'),
    'Sketcher_CreateCircle': ('Sketcher_CreateCircle',),
    'Sketcher_CreateFillet': ('Sketcher_CreateFillet', 'Sketcher_Fillet'),
    'Sketcher_CreateLine': ('Sketcher_CreateLine',),
    'Sketcher_CreateOblong': ('Sketcher_CreateOblong',),
    'Sketcher_CreatePolyline': ('Sketcher_CreatePolyline',),
    'Sketcher_CreateRectangle': ('Sketcher_CreateRectangle',),
    'Sketcher_CreateRectangle_Center': ('Sketcher_CreateRectangle_Center',),
    'Sketcher_CreateSlot': ('Sketcher_CreateSlot',),
    'Sketcher_Dimension': ('Sketcher_Dimension', 'Sketcher_ConstrainAuto'),
    'Sketcher_Intersection': ('Sketcher_Intersection',),
    'Sketcher_Projection': ('Sketcher_Projection',),
    'Sketcher_ToggleConstruction': ('Sketcher_ToggleConstruction',),
    'Sketcher_ValidateSketch': ('Sketcher_ValidateSketch',),
    'Sketcher_ViewSection': ('Sketcher_ViewSection',),
    'Std_Export': ('Std_Export',),
    'Std_Measure': ('Std_Measure', 'Measure_Measure'),
    'Std_ViewFitAll': ('Std_ViewFitAll',),
}


PROTOCOL_VERSION = "1"
REVISION = "v1.0"
HEARTBEAT_TIMEOUT = 3.0
MAX_LINE = 2048
SEQUENCE = re.compile(r"[1-9][0-9]{0,9}")


def command_for(identifier):
    for name in COMMANDS.get(identifier, ()):
        command = Gui.Command.get(name)
        if command is not None:
            return name, command
    return "", None


def command_available(identifier, command):
    if identifier == "Std_Measure" and current_page() != "MAIN":
        return False
    if identifier.startswith("Sketcher_") and identifier != "Sketcher_ValidateSketch":
        if current_page() != "SKETCH":
            return False
    return command is not None and command.isActive()


def command_state(identifier):
    try:
        _, command = command_for(identifier)
        if not command_available(identifier, command):
            return "0"
        if identifier == "Sketcher_ViewSection":
            edited = Gui.activeDocument().getInEdit()
            if hasattr(edited, "SectionView"):
                return "2" if edited.SectionView else "1"
        actions = command.getAction()
        if any(action.isCheckable() and action.isChecked() for action in actions):
            return "2"
        if identifier == "Sketcher_ToggleConstruction":
            # FreeCAD 26.3 signals construction mode with a different QAction icon.
            get_icon = getattr(Gui, "getIcon", None)
            if get_icon is None:
                return "1"
            active_icon = get_icon("Sketcher_ToggleConstruction_Constr")
            if not active_icon.isNull():
                active_image = active_icon.pixmap(24, 24).toImage()
                if any(action.icon().pixmap(24, 24).toImage() == active_image for action in actions):
                    return "2"
        return "1"
    except (AttributeError, RuntimeError):
        return "0"


def current_page():
    document = Gui.activeDocument()
    edited = document.getInEdit() if document else None
    obj = getattr(edited, "Object", edited)
    return "SKETCH" if getattr(obj, "TypeId", "") == "Sketcher::SketchObject" else "MAIN"


class TouchController(QtCore.QObject):
    def __init__(self, window):
        super().__init__(window)
        self.window = window
        self.preferences = App.ParamGet("User parameter:BaseApp/Preferences/Mod/TouchscreenController")
        self.target_port = self.preferences.GetString("Port", "")
        self.handle = None
        self.pending = bytearray()
        self.overlong = False
        self.page = None
        self.polling = False
        self.closed = False
        self.next_heartbeat = 0.0
        self.last_reply = 0.0
        self.connected = False
        self.watch = None
        self.last_states = None
        self.next_state_check = 0.0

        self.timer = QtCore.QTimer(self)
        self.timer.timeout.connect(self.poll)
        self.retry_timer = QtCore.QTimer(self)
        self.retry_timer.setInterval(2000)
        self.retry_timer.timeout.connect(self.connect_port)

        self.dialog = QtWidgets.QDialog(window)
        self.dialog.setWindowTitle(f"Touchscreen Settings - {REVISION}")
        self.ports = QtWidgets.QComboBox(self.dialog)
        self.ports.setEditable(True)
        self.connect_button = QtWidgets.QPushButton("Connect", self.dialog)
        self.connect_button.clicked.connect(self.toggle_connection)
        self.status = QtWidgets.QLabel("Choose the touchscreen COM port and connect.", self.dialog)
        self.status.setWordWrap(True)
        settings = QtWidgets.QFormLayout(self.dialog)
        settings.addRow("Serial port", self.ports)
        settings.addRow(self.connect_button)
        settings.addRow(self.status)
        self.dialog.resize(380, self.dialog.sizeHint().height())

        self.controls = QtWidgets.QMenu("Touchscreen", window)
        action_type = getattr(QtGui, "QAction", None) or QtWidgets.QAction
        action = action_type("Touchscreen Settings…", self.controls)
        action.triggered.connect(self.show_settings)
        self.controls.addAction(action)
        self.attach_menu()
        workbench_activated = getattr(window, "workbenchActivated", None)
        if workbench_activated is not None:
            workbench_activated.connect(self.restore_menu)
        QtWidgets.QApplication.instance().aboutToQuit.connect(self.close)

        if self.target_port:
            self.start_reconnecting("Connecting")

    def attach_menu(self, *_):
        if self.closed:
            return
        menu_bar = self.window.menuBar()
        if self.controls.menuAction() not in menu_bar.actions():
            menu_bar.addMenu(self.controls)

    def restore_menu(self, *_):
        QtCore.QTimer.singleShot(0, self.attach_menu)

    def show_settings(self):
        if self.ports.isEnabled():
            selected = self.ports.currentText() or self.target_port or self.preferences.GetString("Port", "")
            self.ports.clear()
            self.ports.addItems(list_ports())
            if selected:
                self.ports.setEditText(selected)
        self.dialog.show()
        self.dialog.raise_()
        self.dialog.activateWindow()

    def show_status(self, message):
        self.status.setText(message)
        self.window.statusBar().showMessage(message, 5000)

    def start_reconnecting(self, verb="Reconnecting"):
        self.connect_button.setText("Pause reconnect")
        self.ports.setEnabled(False)
        self.ports.setEditText(self.target_port)
        self.show_status(f"{verb} touchscreen on {self.target_port}…")
        self.retry_timer.start()

    def toggle_connection(self):
        if self.target_port:
            self.target_port = ""
            self.retry_timer.stop()
            self.notify_disconnect()
            self.disconnect_port("Touchscreen disconnected. Reconnect is paused for this session.")
            return

        name = self.ports.currentText().strip().upper()
        if not re.fullmatch(r"COM[1-9][0-9]*", name):
            self.show_status("Enter the touchscreen COM port, for example COM7.")
            return
        self.target_port = name
        self.start_reconnecting("Connecting")
        self.connect_port()

    def connect_port(self):
        if self.handle is not None or not self.target_port:
            return
        try:
            self.handle = open_port(self.target_port)
        except OSError as error:
            self.status.setText(f"Waiting for {self.target_port}. {error}")
            return
        self.retry_timer.stop()
        self.connect_button.setText("Disconnect")
        self.ports.setEnabled(False)
        self.ports.setEditText(self.target_port)
        self.status.setText(f"Checking touchscreen on {self.target_port}…")
        self.next_heartbeat = 0.0
        self.last_reply = time.monotonic()
        self.connected = False
        self.timer.start(25)

    def disconnect_port(self, message):
        self.timer.stop()
        if self.handle is not None:
            kernel.CloseHandle(self.handle)
            self.handle = None
        self.pending = bytearray()
        self.overlong = False
        self.page = None
        self.watch = None
        self.connected = False
        if self.target_port:
            self.start_reconnecting()
            self.status.setText(f"{message} Retrying {self.target_port}…")
        else:
            self.connect_button.setText("Connect")
            self.ports.setEnabled(True)
            self.show_status(message)

    def notify_disconnect(self):
        if self.handle is not None:
            self.write_frame("DISCONNECT", report_error=False)

    def write_frame(self, frame, report_error=True):
        message = (frame + "\n").encode("ascii")
        buffer = ctypes.create_string_buffer(message)
        count = wintypes.DWORD()
        if not kernel.WriteFile(self.handle, buffer, len(message), ctypes.byref(count), None):
            if report_error:
                self.disconnect_port(str(ctypes.WinError(ctypes.get_last_error())))
            return False
        if count.value != len(message):
            if report_error:
                self.disconnect_port("Timed out writing to the touchscreen.")
            return False
        return True

    def sync_screen(self):
        page = current_page()
        if page != self.page:
            self.watch = None
            if self.write_frame(f"SCREEN|{page}"):
                self.page = page

    def sync_states(self, now):
        if self.watch is None or now < self.next_state_check:
            return
        self.next_state_check = now + 0.2
        generation, identifiers = self.watch
        states = "".join(command_state(identifier) for identifier in identifiers)
        if states != self.last_states and self.write_frame(f"STATE|{generation}|{states}"):
            self.last_states = states

    def poll(self):
        if self.polling or self.handle is None:
            return
        self.polling = True
        try:
            self.read_serial()
            if self.handle is None:
                return
            now = time.monotonic()
            if now - self.last_reply >= HEARTBEAT_TIMEOUT:
                reason = ("The touchscreen stopped responding." if self.connected else
                          "No v1.0 handshake from the touchscreen.")
                self.disconnect_port(reason)
                return
            if not self.connected:
                return
            if now >= self.next_heartbeat:
                self.next_heartbeat = now + 1.0
                if not self.write_frame("PING"):
                    return
            self.sync_screen()
            self.sync_states(now)
        finally:
            self.polling = False

    def read_serial(self):
        buffer = ctypes.create_string_buffer(1024)
        count = wintypes.DWORD()
        if not kernel.ReadFile(self.handle, buffer, len(buffer), ctypes.byref(count), None):
            self.disconnect_port(str(ctypes.WinError(ctypes.get_last_error())))
            return
        for byte in buffer.raw[:count.value]:
            if self.handle is None:
                return
            if byte == 10:
                if not self.overlong:
                    self.handle_frame(self.pending.decode("ascii", errors="replace").rstrip("\r"))
                self.pending.clear()
                self.overlong = False
            elif not self.overlong:
                if len(self.pending) < MAX_LINE:
                    self.pending.append(byte)
                else:
                    self.overlong = True

    def handle_frame(self, frame):
        fields = frame.split("|")
        if len(fields) == 2 and fields[0] == "HELLO":
            self.last_reply = time.monotonic()
            if fields[1] != PROTOCOL_VERSION:
                self.connected = False
                self.page = None
                self.watch = None
                self.write_frame(f"VERSION|{PROTOCOL_VERSION}")
                self.show_status(f"Touchscreen protocol mismatch. Install matching {REVISION} firmware.")
                return
            if not self.write_frame(f"WELCOME|{PROTOCOL_VERSION}"):
                return
            self.connected = True
            self.page = None
            self.watch = None
            self.next_heartbeat = 0.0
            self.preferences.SetString("Port", self.target_port)
            self.show_status(f"Touchscreen {REVISION} connected on {self.target_port}.")
            self.sync_screen()
            return
        if not self.connected:
            return
        if frame == "PONG":
            self.last_reply = time.monotonic()
        elif len(fields) == 3 and fields[0] == "WATCH" and SEQUENCE.fullmatch(fields[1]):
            identifiers = fields[2].split(",") if fields[2] else []
            if len(identifiers) <= 48:
                self.watch = fields[1], identifiers
                self.last_states = None
                self.next_state_check = 0.0
        elif len(fields) == 4 and fields[0] == "RUN" and SEQUENCE.fullmatch(fields[1]):
            self.run_command(*fields[1:])

    def run_command(self, sequence, page, identifier):
        result = "UNAVAILABLE"
        if page != current_page():
            result = "STALE_SCREEN"
        else:
            try:
                name, command = command_for(identifier)
                if command_available(identifier, command):
                    if name.startswith("PartDesign_"):
                        workbench = Gui.activeWorkbench()
                        if workbench is None or workbench.name() != "PartDesignWorkbench":
                            Gui.activateWorkbench("PartDesignWorkbench")
                    if page != current_page():
                        result = "STALE_SCREEN"
                    elif command.isActive():
                        if not self.write_frame(f"RECEIVED|{sequence}"):
                            return
                        Gui.runCommand(name)
                        result = "OK"
            except Exception as error:
                result = "ERROR"
                self.show_status(f"{identifier}: {error}")
        self.write_frame(f"RESULT|{sequence}|{result}")
        if result == "OK":
            self.show_status(f"Sent to FreeCAD · {identifier}")
        elif result == "UNAVAILABLE":
            self.show_status(f"Command unavailable · {identifier}")
        self.next_state_check = 0.0

    def close(self):
        if self.closed:
            return
        self.closed = True
        self.target_port = ""
        self.retry_timer.stop()
        self.notify_disconnect()
        self.disconnect_port("Touchscreen disconnected.")
        self.dialog.close()
        self.window.menuBar().removeAction(self.controls.menuAction())
        self.dialog.deleteLater()
        self.controls.deleteLater()


def start():
    window = Gui.getMainWindow()
    previous = getattr(window, "_touch_controller", None)
    if previous is not None:
        previous.close()
        previous.deleteLater()
    window._touch_controller = TouchController(window)
