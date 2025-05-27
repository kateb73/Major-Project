import serial
import struct
import time
import tkinter as tk
from tkinter import ttk, scrolledtext
import threading
from datetime import datetime
import random
import math

PACKET_SIZE = 7 
SENTINEL_1 = 0xAA
SENTINEL_2 = 0x55

SOFTPOT = 0
COLOUR_VALUES = 1
GENERAL_MSG = 2

class IDInterfaceGUI:
    def __init__(self, root):
        self.root = root
        self.root.title("ID Interface Monitor")
        self.root.geometry("800x600")
        self.root.configure(bg='#2c3e50')
        
        # Serial connection
        self.ser = None
        self.running = False
        self.current_age = 0
        
        self.setup_gui()
        self.connect_serial()
        
    def setup_gui(self):
        # Main title
        title_label = tk.Label(
            self.root, 
            text="ID Scanner Interface", 
            font=('Arial', 20, 'bold'),
            fg='white',
            bg='#2c3e50'
        )
        title_label.pack(pady=20)
        
        # Age display frame
        age_frame = tk.Frame(self.root, bg='#2c3e50')
        age_frame.pack(pady=10)
        
        tk.Label(
            age_frame, 
            text="Current Age:", 
            font=('Arial', 14, 'bold'),
            fg='white',
            bg='#2c3e50'
        ).pack(side=tk.LEFT)
        
        self.age_label = tk.Label(
            age_frame, 
            text="0", 
            font=('Arial', 14, 'bold'),
            fg='#e74c3c',
            bg='#2c3e50'
        )
        self.age_label.pack(side=tk.LEFT, padx=10)
        
        # Slider frame
        slider_frame = tk.Frame(self.root, bg='#2c3e50')
        slider_frame.pack(pady=20, padx=40, fill=tk.X)
        
        tk.Label(
            slider_frame, 
            text="Softpot Position", 
            font=('Arial', 12, 'bold'),
            fg='white',
            bg='#2c3e50'
        ).pack()
        
        # Visual slider representation
        self.slider_canvas = tk.Canvas(
            slider_frame, 
            width=600, 
            height=60, 
            bg='#34495e',
            highlightthickness=0
        )
        self.slider_canvas.pack(pady=10)
        
        # Draw slider track
        self.slider_canvas.create_rectangle(50, 20, 550, 40, fill='#7f8c8d', outline='#95a5a6')
        
        # Age markers
        for i in range(0, 101, 10):
            x = 50 + (i * 500 / 100)
            self.slider_canvas.create_line(x, 15, x, 45, fill='#bdc3c7', width=1)
            if i % 20 == 0:
                self.slider_canvas.create_text(x, 10, text=str(i), fill='white', font=('Arial', 8))
        
        # Slider indicator (initially at position 0)
        self.slider_indicator = self.slider_canvas.create_oval(45, 15, 55, 45, fill='#e74c3c', outline='#c0392b', width=2)
        
        # Connection status
        status_frame = tk.Frame(self.root, bg='#2c3e50')
        status_frame.pack(pady=10)
        
        tk.Label(
            status_frame, 
            text="Connection Status:", 
            font=('Arial', 10),
            fg='white',
            bg='#2c3e50'
        ).pack(side=tk.LEFT)
        
        self.status_label = tk.Label(
            status_frame, 
            text="Connecting...", 
            font=('Arial', 10, 'bold'),
            fg='#f39c12',
            bg='#2c3e50'
        )
        self.status_label.pack(side=tk.LEFT, padx=10)
        
        # Messages frame
        messages_frame = tk.Frame(self.root, bg='#2c3e50')
        messages_frame.pack(pady=20, padx=40, fill=tk.BOTH, expand=True)
        
        tk.Label(
            messages_frame, 
            text="Messages Log", 
            font=('Arial', 12, 'bold'),
            fg='white',
            bg='#2c3e50'
        ).pack(anchor=tk.W)
        
        # Scrolled text widget for messages
        self.messages_text = scrolledtext.ScrolledText(
            messages_frame,
            height=12,
            font=('Courier', 10),
            bg='#34495e',
            fg='white',
            insertbackground='white',
            selectbackground='#3498db'
        )
        self.messages_text.pack(fill=tk.BOTH, expand=True, pady=5)
        
        # Clear messages button
        clear_btn = tk.Button(
            messages_frame,
            text="Clear Messages",
            command=self.clear_messages,
            bg='#e74c3c',
            fg='white',
            font=('Arial', 10),
            relief=tk.FLAT,
            padx=20
        )
        clear_btn.pack(pady=5)
        
        # Overlay for JACKPOT/FAIL flash
        self.overlay_frame = tk.Frame(self.root, bg='black')
        self.overlay_label = tk.Label(
            self.overlay_frame,
            text="",
            font=('Arial', 150, 'bold'),  # Increased from 80 to 150
            fg='white',
            bg='black'
        )
        self.overlay_label.pack(expand=True)
        
        # Canvas for fireworks/clowns (behind the text)
        self.animation_canvas = tk.Canvas(
            self.overlay_frame,
            bg='black',
            highlightthickness=0
        )
        self.animation_canvas.place(x=0, y=0, relwidth=1, relheight=1)
        
        # Bring text to front
        self.overlay_label.lift()
        
        # Animation variables
        self.animation_active = False
        self.animation_particles = []
        
    def connect_serial(self):
        try:
            self.ser = serial.Serial('/dev/tty.usbmodem103', 115200, timeout=1)
            self.ser.flushInput()
            time.sleep(1)
            self.status_label.config(text="Connected", fg='#27ae60')
            self.add_message("Serial connection established")
            self.running = True
            
            # Start the serial reading thread
            self.serial_thread = threading.Thread(target=self.read_serial_data, daemon=True)
            self.serial_thread.start()
            
        except Exception as e:
            self.status_label.config(text=f"Error: {str(e)}", fg='#e74c3c')
            self.add_message(f"Connection failed: {str(e)}")
    
    def add_message(self, message):
        timestamp = datetime.now().strftime("%H:%M:%S")
        formatted_message = f"[{timestamp}] {message}\n"
        
        self.messages_text.insert(tk.END, formatted_message)
        self.messages_text.see(tk.END)
        
    def clear_messages(self):
        self.messages_text.delete(1.0, tk.END)
        
    def show_pokies_flash(self, message, color):
        # Configure the overlay
        self.overlay_label.config(text=message, fg=color)
        
        # Show overlay covering entire window
        self.overlay_frame.place(x=0, y=0, relwidth=1, relheight=1)
        
        # Start appropriate animation
        if message == "JACKPOT":
            self.start_win_fireworks()
            # JACKPOT screen stays permanently - no auto-hide
        elif message == "FAIL":
            self.start_fail_clowns()
            # Hide overlay after 3 seconds for FAIL only
            self.root.after(6000, self.hide_pokies_flash)
        
    def hide_pokies_flash(self):
        self.animation_active = False
        self.animation_canvas.delete("all")
        self.animation_particles = []
        self.overlay_frame.place_forget()
        
    def start_win_fireworks(self):
        self.animation_active = True
        self.animation_particles = []
        self.create_erratic_firework()
        self.animate_fireworks()
        
    def create_erratic_firework(self):
        if not self.animation_active:
            return
            
        # Get canvas dimensions
        canvas_width = self.root.winfo_width()
        canvas_height = self.root.winfo_height()
        
        # Random explosion center - more erratic positioning
        x = random.randint(50, max(50, canvas_width - 50))
        y = random.randint(50, max(50, canvas_height - 100))
        
        # Red color variations for more dramatic effect
        red_colors = ['#FF0000', '#DC143C', '#B22222', '#8B0000', '#FF4500', '#FF6347', '#CD5C5C', '#F08080']
        color = random.choice(red_colors)
        
        # Create more particles with more erratic behavior
        num_particles = random.randint(25, 40)  # Increased particle count
        for _ in range(num_particles):
            angle = random.uniform(0, 2 * math.pi)
            # More erratic speed variation
            speed = random.uniform(1, 12)  # Increased speed range
            
            particle = {
                'x': x,
                'y': y,
                'vx': math.cos(angle) * speed + random.uniform(-2, 2),  # Added randomness
                'vy': math.sin(angle) * speed + random.uniform(-2, 2),  # Added randomness
                'color': color,
                'life': random.randint(40, 80),  # Longer life for more chaos
                'max_life': random.randint(40, 80),
                'erratic_factor': random.uniform(0.5, 2.0)  # Individual erratic behavior
            }
            self.animation_particles.append(particle)
            
        # Schedule next firework more frequently for chaos
        if self.animation_active:
            self.root.after(random.randint(100, 300), self.create_erratic_firework)
            
    def animate_fireworks(self):
        if not self.animation_active:
            return
            
        # Clear canvas
        self.animation_canvas.delete("all")
        
        # Update and draw particles
        particles_to_remove = []
        for i, particle in enumerate(self.animation_particles):
            # More erratic movement
            particle['x'] += particle['vx'] * particle['erratic_factor']
            particle['y'] += particle['vy'] * particle['erratic_factor']
            
            # Erratic gravity and air resistance
            particle['vy'] += random.uniform(0.05, 0.2)  # Variable gravity
            particle['vx'] *= random.uniform(0.97, 0.995)  # Variable air resistance
            particle['vy'] *= random.uniform(0.97, 0.995)
            
            # Add random jitter for erratic behavior
            particle['vx'] += random.uniform(-0.5, 0.5)
            particle['vy'] += random.uniform(-0.5, 0.5)
            
            # Decrease life
            particle['life'] -= 1
            
            # Calculate alpha based on remaining life
            alpha = particle['life'] / particle['max_life']
            if alpha <= 0:
                particles_to_remove.append(i)
                continue
                
            # Draw particle with variable size for more chaos
            size = max(1, int(alpha * random.uniform(3, 8)))
            self.animation_canvas.create_oval(
                particle['x'] - size, particle['y'] - size,
                particle['x'] + size, particle['y'] + size,
                fill=particle['color'], outline=particle['color']
            )
            
        # Remove dead particles
        for i in reversed(particles_to_remove):
            del self.animation_particles[i]
            
        # Continue animation
        if self.animation_active:
            self.root.after(16, self.animate_fireworks)  # ~60 FPS
    
    def start_fail_clowns(self):
        self.animation_active = True
        self.animation_particles = []
        self.create_clown_wave()
        self.animate_clowns()
        
    def create_clown_wave(self):
        if not self.animation_active:
            return
            
        # Get canvas dimensions
        canvas_width = self.root.winfo_width()
        canvas_height = self.root.winfo_height()
        
        # Create multiple clowns
        num_clowns = random.randint(3, 6)
        for _ in range(num_clowns):
            # Start from random side of screen
            start_side = random.choice(['left', 'right', 'top'])
            
            if start_side == 'left':
                x = -50
                y = random.randint(50, canvas_height - 100)
                vx = random.uniform(3, 8)
                vy = random.uniform(-2, 2)
            elif start_side == 'right':
                x = canvas_width + 50
                y = random.randint(50, canvas_height - 100)
                vx = random.uniform(-8, -3)
                vy = random.uniform(-2, 2)
            else:  # top
                x = random.randint(50, canvas_width - 50)
                y = -50
                vx = random.uniform(-3, 3)
                vy = random.uniform(3, 8)
            
            clown = {
                'x': x,
                'y': y,
                'vx': vx,
                'vy': vy,
                'bounce_phase': random.uniform(0, 2 * math.pi),
                'bounce_amplitude': random.uniform(50, 100),  # more bounce
                'life': random.randint(200, 300),  # lives longer
                'size': random.randint(60, 100),   # bigger emoji
                'rotation': random.uniform(0, 360)
            }

            self.animation_particles.append(clown)
            
        # Schedule next wave
        if self.animation_active:
            self.root.after(random.randint(800, 1500), self.create_clown_wave)
            
    def animate_clowns(self):
        if not self.animation_active:
            return
            
        # Clear canvas
        self.animation_canvas.delete("all")
        
        # Get canvas dimensions
        canvas_width = self.root.winfo_width()
        canvas_height = self.root.winfo_height()
        
        # Update and draw clowns
        particles_to_remove = []
        for i, clown in enumerate(self.animation_particles):
            # Update position with bouncing effect
            clown['x'] += clown['vx']
            clown['y'] += clown['vy'] + math.sin(clown['bounce_phase']) * 2
            
            # Update bounce phase for continuous bouncing
            clown['bounce_phase'] += 0.3
            
            # Add gravity effect
            clown['vy'] += 0.1
            
            # Bounce off bottom
            if clown['y'] > canvas_height - clown['size']:
                clown['y'] = canvas_height - clown['size']
                clown['vy'] = -abs(clown['vy']) * 0.8  # Bounce up
                
            # Bounce off top
            if clown['y'] < clown['size']:
                clown['y'] = clown['size']
                clown['vy'] = abs(clown['vy']) * 0.8  # Bounce down
            
            # Update rotation
            clown['rotation'] += random.uniform(-10, 10)
            
            # Decrease life
            clown['life'] -= 1
            
            # Remove if off screen or life expired
            if (clown['life'] <= 0 or 
                clown['x'] < -100 or clown['x'] > canvas_width + 100 or
                clown['y'] > canvas_height + 100):
                particles_to_remove.append(i)
                continue
                
            # Draw clown emoji
            # Note: tkinter doesn't handle emoji rotation well, so we'll use text
            self.animation_canvas.create_text(
                clown['x'], clown['y'],
                text="🤡",
                font=('Arial', clown['size']),
                fill='white'
            )
            
        # Remove dead clowns
        for i in reversed(particles_to_remove):
            del self.animation_particles[i]
            
        # Continue animation
        if self.animation_active:
            self.root.after(16, self.animate_clowns)  # ~60 FPS
        
    def update_slider_position(self, age):
        # Calculate position on slider (0-100 maps to x coordinates 50-550)
        x_pos = 50 + (age * 500 / 100)
        
        # Update slider indicator position
        self.slider_canvas.coords(self.slider_indicator, x_pos-5, 15, x_pos+5, 45)
        
        # Update age display
        self.age_label.config(text=str(age))
        
        # Change color based on age
        if age < 18:
            color = '#e74c3c'  # Red for under 18
        else:
            color = '#27ae60'  # Green for 18+
            
        self.slider_canvas.itemconfig(self.slider_indicator, fill=color)
        self.age_label.config(fg=color)
    
    def receive_and_unpack_buffer(self, ser):
        # Wait for the sentinel bytes
        while True:
            byte = ser.read(1)
            if not byte:  # Timeout
                return None, None
            if byte == bytes([SENTINEL_1]):
                byte = ser.read(1)
                if not byte:  # Timeout
                    return None, None
                if byte == bytes([SENTINEL_2]):
                    break

        # Read the remaining header bytes
        header_length = 3
        header_buffer = ser.read(header_length)
        if len(header_buffer) < header_length:
            return None, None
            
        header_buffer = bytes([SENTINEL_1, SENTINEL_2]) + header_buffer

        # Check the entire header was loaded
        if len(header_buffer) < 5:
            return None, None

        # unpack the header
        sentinel1, sentinel2, message_type, data_length = struct.unpack('<BBBH', header_buffer[:5])
        # double check the header
        if sentinel1 != SENTINEL_1 or sentinel2 != SENTINEL_2:
            return None, None
        
        # Read the data based on the data length specified in the header
        data_buffer = ser.read(data_length)
        if len(data_buffer) < data_length:
            return None, None

        return message_type, data_buffer
    
    def read_serial_data(self):
        while self.running and self.ser and self.ser.is_open:
            try:
                message_type, data_buffer = self.receive_and_unpack_buffer(self.ser)
                
                if message_type is None:
                    continue
                    
                if message_type == SOFTPOT:
                    value = struct.unpack('<H', data_buffer)[0]
                    age = (value * 100) // 4095
                    self.current_age = age
                    
                    # Update GUI in main thread
                    self.root.after(0, self.update_slider_position, age)

                elif message_type == GENERAL_MSG:
                    value = struct.unpack('<H', data_buffer)[0]
                    
                    messages = {
                        1: "Woah woah there buddy! Let check your ID first.",
                        2: "Unlucky pal! It seems you are under the age of 18. Get a better fake or wait a couple years. See you then smalltimer!",
                        3: "Congratulations legend! Come on in and try your luck on the pokies!",
                        4: "ERROR",
                        5: "Level failed! Press the button to restart the level.",
                        6: "Level passed! Press the button to move onto the next level.",
                        7: "You have successfully balanced the drinks. Now try your luck again!",
                        8: "Jackpot",
                        9: "Try again"
                    }
                    
                    message = messages.get(value, f"Unknown message code: {value}")
                    
                    # Special handling for JACKPOT/FAIL messages
                    if value == 8:  # JACKPOT
                        self.root.after(0, self.show_pokies_flash, "JACKPOT", '#27ae60')  # Green
                        self.root.after(0, self.add_message, message)
                    elif value == 9:  # FAILURE
                        self.root.after(0, self.show_pokies_flash, "FAIL", '#e74c3c')  # Red
                        self.root.after(0, self.add_message, message)
                    else:
                        # Update GUI in main thread for other messages
                        self.root.after(0, self.add_message, message)
                    
            except Exception as e:
                if self.running:  # Only log if we're still supposed to be running
                    self.root.after(0, self.add_message, f"Serial error: {str(e)}")
                break
    
    def on_closing(self):
        self.running = False
        if self.ser and self.ser.is_open:
            self.ser.close()
        self.root.destroy()

if __name__ == "__main__":
    root = tk.Tk()
    app = IDInterfaceGUI(root)
    root.protocol("WM_DELETE_WINDOW", app.on_closing)
    root.mainloop()