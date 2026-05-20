import cv2
import time
import math
import numpy as np
import threading
import os
import socket 
import base64
from Crypto.Cipher import AES
from Crypto.Util.Padding import pad
from ursina import *

# ==========================================
# 0. CYBERSECURITY CONFIGURATION
# ==========================================
# 16-byte key for AES-128
SECRET_KEY = b'PrismSecureKey12' 
IV = b'PrismInitVector1'

def encrypt_command(command):
    """Encrypts a string command using AES-128 CBC mode."""
    cipher = AES.new(SECRET_KEY, AES.MODE_CBC, IV)
    padded_data = pad(command.encode(), AES.block_size)
    encrypted_bytes = cipher.encrypt(padded_data)
    return base64.b64encode(encrypted_bytes)

# --- THE NEW LOCAL GPU IMPORT ---
from inference import get_model

# ==========================================
# 1. AI & BACKGROUND VISION & NETWORKING
# ==========================================
ESP32_IP = "192.168.137.166" 
UDP_PORT = 4210
# Secure stream with a simple token (can be expanded to full auth)
STREAM_TOKEN = "PRISM_SECURE_789"
VIDEO_SOURCE = f"http://{ESP32_IP}:81/stream?token={STREAM_TOKEN}" 

cv2.setNumThreads(1)

# Networking Setup
sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
last_udp_cmd = "STP"
is_beeping = False

latest_frame = np.zeros((480, 640, 3), dtype=np.uint8)
shared_boxes = []     
system_running = True

# --- LOAD MODEL LOCALLY ON RTX 3050 ---
print("Loading Local AI Model onto RTX 3050...")
LOCAL_MODEL = get_model(model_id="pothole-detection-8teb7/1", api_key="BqX6xWZGcwGoZRgT4M0B")
print("Model loaded successfully!")


def get_class_color(class_name):
    if class_name.lower() == "pothole": return (0, 0, 255)
    return (0, 255, 0)      

def camera_thread():
    global latest_frame, system_running
    cap = cv2.VideoCapture(VIDEO_SOURCE)
    cap.set(cv2.CAP_PROP_BUFFERSIZE, 1) 
    
    print("Camera Thread: Connected to ESP32!")
    while system_running:
        ret, frame = cap.read()
        if ret: latest_frame = frame
        else: time.sleep(0.01) 
    cap.release()

def ai_vision_thread():
    global latest_frame, shared_boxes, system_running
    
    while system_running:
        frame_to_process = latest_frame.copy() 
        
        if frame_to_process.any(): 
            try:
                # Run inference purely on your local hardware
                results = LOCAL_MODEL.infer(frame_to_process)
                
                # Handle Roboflow's local object format
                predictions = results[0].predictions if isinstance(results, list) else results.predictions
                
                boxes_data = []
                for pred in predictions:
                    # Depending on package version, predictions are either objects or dicts
                    try:
                        conf = pred.confidence
                        x, y = pred.x, pred.y
                        width, height = pred.width, pred.height
                        name = pred.class_name
                    except AttributeError:
                        conf = pred["confidence"]
                        x, y = pred["x"], pred["y"]
                        width, height = pred["width"], pred["height"]
                        name = pred["class"]
                        
                    if conf > 0.40: 
                        x1 = int(x - (width / 2))
                        y1 = int(y - (height / 2))
                        x2 = int(x + (width / 2))
                        y2 = int(y + (height / 2))
                        
                        boxes_data.append((x1, y1, x2, y2, conf, name, 0))
                
                shared_boxes = boxes_data
            except Exception as e:
                print(f"Local AI Error: {e}")

        # Because we aren't uploading to the internet anymore, 
        # we can drop the sleep time down so it updates super fast!
        time.sleep(0.05) 

threading.Thread(target=camera_thread, daemon=True).start()
threading.Thread(target=ai_vision_thread, daemon=True).start()

# Dashboard Logic Variables
PHOTO_DIR = os.path.join(os.path.dirname(__file__), "rover_photos")
if not os.path.exists(PHOTO_DIR):
    os.makedirs(PHOTO_DIR)

rover_x, rover_y, rover_heading = 0.0, 0.0, 0.0
path_history, pothole_database = [], []
cooldown = 0
hovered_file, clicked_file = None, None
m_x, m_y = -1000, -1000

# ==========================================
# 2. URSINA PHYSICS ENGINE
# ==========================================
window.borderless = False 
window.size = (400, 300) 
window.title = "SLIR - Toggle Controls: W/A/S/D. Space to Stop!"
app = Ursina(vsync=True)

rover_base = Entity(y=0)

# Toggle Control States
auto_speed = 0.0
max_speed = 40.0
auto_steer = 0.0

# ==========================================
# 3. INTERACTION & INPUT ENGINE
# ==========================================
def input(key):
    global system_running, auto_speed, auto_steer
    if key == 'q':
        system_running = False
        application.quit()
        
    # --- NEW TOGGLE LOGIC ---
    if key == 'w':
        auto_speed = max_speed if auto_speed != max_speed else 0.0
    elif key == 's':
        auto_speed = -max_speed if auto_speed != -max_speed else 0.0
    elif key == 'space': # Emergency Stop
        auto_speed = 0.0
        auto_steer = 0.0
        
    if key == 'a':
        auto_steer = -45.0 if auto_steer != -45.0 else 0.0
    elif key == 'd':
        auto_steer = 45.0 if auto_steer != 45.0 else 0.0

def dashboard_mouse_callback(event, x, y, flags, param):
    global m_x, m_y, clicked_file, hovered_file
    if x >= 640: 
        m_x, m_y = x - 640, y
        if event == cv2.EVENT_LBUTTONDOWN and hovered_file:
            clicked_file = hovered_file
    else: m_x, m_y = -1000, -1000 

cv2.namedWindow("SLIR - FSD Dashboard")
cv2.setMouseCallback("SLIR - FSD Dashboard", dashboard_mouse_callback)

# ==========================================
# 4. UNIFIED UPDATE LOOP
# ==========================================
def update():
    global rover_x, rover_y, rover_heading, cooldown
    global hovered_file, clicked_file, last_udp_cmd, is_beeping

    dt = time.dt
    
    # --- 1. PLAYER PHYSICS & UDP TRANSMISSION ---
    new_cmd = "STP"
    if auto_speed > 0: new_cmd = "FWD"
    elif auto_speed < 0: new_cmd = "REV"
    
    if auto_steer < 0: new_cmd = "LFT" if auto_speed >= 0 else "RGT"
    elif auto_steer > 0: new_cmd = "RGT" if auto_speed >= 0 else "LFT"

    if new_cmd != last_udp_cmd:
        try:
            encrypted_payload = encrypt_command(new_cmd)
            sock.sendto(encrypted_payload, (ESP32_IP, UDP_PORT))
            last_udp_cmd = new_cmd
        except Exception as e:
            print(f"UDP Error: {e}")

    rover_base.rotation_y += auto_steer * dt * (auto_speed / max_speed) if auto_speed != 0 else 0
    rover_base.position += rover_base.forward * auto_speed * dt
    
    if rover_base.z > 3900: rover_base.z -= 4000

    rover_heading = rover_base.rotation_y
    rover_x = rover_base.x * 12 
    rover_y = -rover_base.z * 12 

    if len(path_history) == 0 or math.hypot(rover_x - path_history[-1][0], rover_y - path_history[-1][1]) > 5:
        path_history.append((rover_x, rover_y))
        if len(path_history) > 4000: path_history.pop(0)

    # --- 2. OPENCV DRAWING ENGINE ---
    display_frame = latest_frame.copy() 
    current_boxes = shared_boxes.copy() 
    live_radar_objects = []

    map_canvas = np.full((480, 640, 3), (20, 25, 30), dtype=np.uint8)
    cv2.putText(map_canvas, "GPS SURVEY RADAR", (15, 25), cv2.FONT_HERSHEY_SIMPLEX, 0.6, (200, 200, 200), 2)
    for i in range(0, 640, 40): cv2.line(map_canvas, (i, 0), (i, 480), (40, 45, 50), 1)
    for i in range(0, 480, 40): cv2.line(map_canvas, (0, i), (640, i), (40, 45, 50), 1)

    center_x, center_y = 320, 240
    scale = 0.12 
    pothole_in_view = False 

    for (x1, y1, x2, y2, conf, name, cls) in current_boxes:
        obj_color = get_class_color(name)
        cx = int((x1 + x2) / 2)
        cy = int((y1 + y2) / 2)
        
        height_px = max(1, y2 - y1)
        pseudo_depth = 12000 / height_px  
        angle_offset = (cx - 320) / 320.0 * 30 

        obj_heading = rover_heading + angle_offset
        map_x = rover_x + pseudo_depth * math.sin(math.radians(obj_heading))
        map_y = rover_y - pseudo_depth * math.cos(math.radians(obj_heading))
        live_radar_objects.append({'map_x': map_x, 'map_y': map_y, 'name': name, 'color': obj_color})

        if name.lower() == "pothole":
            pothole_in_view = True
            radius = int((x2 - x1 + y2 - y1) / 4)
            cv2.circle(display_frame, (cx, cy), radius, obj_color, 3)
            cv2.putText(display_frame, f"POTHOLE {conf:.2f}", (x1, y1 - 10), cv2.FONT_HERSHEY_SIMPLEX, 0.6, obj_color, 2)
            
            if cooldown == 0:
                filename = f"pothole_cap_{int(time.time())}.jpg"
                filepath = os.path.join(PHOTO_DIR, filename)
                cv2.imwrite(filepath, display_frame) 
                pothole_database.append({'x': rover_x, 'y': rover_y, 'file': filepath})
                cooldown = 40
        else:
            cv2.rectangle(display_frame, (x1, y1), (x2, y2), obj_color, 2)
            cv2.putText(display_frame, f"{name.title()} {conf:.2f}", (x1, y1 - 10), cv2.FONT_HERSHEY_SIMPLEX, 0.5, obj_color, 2)

    if pothole_in_view and not is_beeping:
        try: 
            encrypted_beep = encrypt_command("BEEP")
            sock.sendto(encrypted_beep, (ESP32_IP, UDP_PORT))
            is_beeping = True
        except: pass
    elif not pothole_in_view and is_beeping:
        is_beeping = False

    if cooldown > 0: cooldown -= 1

    for px, py in path_history:
        mx, my = int(center_x + px * scale), int(center_y + py * scale)
        if 0 <= mx < 640 and 0 <= my < 480: cv2.circle(map_canvas, (mx, my), 2, (0, 255, 0), -1)

    hovered_file = None
    for hazard in pothole_database:
        mx, my = int(center_x + hazard['x'] * scale), int(center_y + hazard['y'] * scale)
        if 0 <= mx < 640 and 0 <= my < 480:
            cv2.circle(map_canvas, (mx, my), 10, (0, 0, 150), 2)
            cv2.circle(map_canvas, (mx, my), 5, (0, 0, 255), -1)
            
            if math.hypot(m_x - mx, m_y - my) < 15:
                cv2.circle(map_canvas, (mx, my), 14, (255, 255, 255), 2)
                hovered_file = hazard['file']

    for obj in live_radar_objects:
        mx, my = int(center_x + obj['map_x'] * scale), int(center_y + obj['map_y'] * scale)
        if 0 <= mx < 640 and 0 <= my < 480:
            cv2.circle(map_canvas, (mx, my), 6, obj['color'], -1)

    rover_screen_x, rover_screen_y = int(center_x + rover_x * scale), int(center_y + rover_y * scale)
    if 0 <= rover_screen_x < 640 and 0 <= rover_screen_y < 480:
        arrow_pts = np.array([
            [rover_screen_x + 12*math.sin(math.radians(rover_heading)), rover_screen_y - 12*math.cos(math.radians(rover_heading))],
            [rover_screen_x + 8*math.sin(math.radians(rover_heading + 140)), rover_screen_y - 8*math.cos(math.radians(rover_heading + 140))],
            [rover_screen_x + 8*math.sin(math.radians(rover_heading - 140)), rover_screen_y - 8*math.cos(math.radians(rover_heading - 140))]
        ], np.int32)
        cv2.fillPoly(map_canvas, [arrow_pts], (0, 210, 255))

    if hovered_file and os.path.exists(hovered_file):
        thumb = cv2.imread(hovered_file)
        if thumb is not None:
            thumb = cv2.resize(thumb, (200, 150))
            draw_x, draw_y = min(m_x + 15, 440), min(m_y + 15, 330)
            map_canvas[draw_y:draw_y+150, draw_x:draw_x+200] = thumb
            cv2.rectangle(map_canvas, (draw_x, draw_y), (draw_x+200, draw_y+150), (255, 255, 255), 2)

    # --- 3. STITCH FRAMES TOGETHER & RENDER ---
    if display_frame.shape[0] > 0 and display_frame.shape[1] > 0:
        dashboard_view = np.hstack((display_frame, map_canvas))
        cv2.imshow("SLIR - FSD Dashboard", dashboard_view)
        cv2.waitKey(1)

    # --- FIXED: Only one inspection window now (no more spawning many windows) ---
    if clicked_file:
        full_img = cv2.imread(clicked_file)
        if full_img is not None:
            cv2.namedWindow("SLIR - POTHOLE INSPECTION", cv2.WINDOW_NORMAL)
            cv2.imshow("SLIR - POTHOLE INSPECTION", full_img)
        clicked_file = None

app.run()