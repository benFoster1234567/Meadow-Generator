# Procedural Foliage Generation with Fractal-based Trees (Work in Progress)

Features adjustable tree generation settings, and grass swaying in the wind, adjustable camera.
Rendering with deferred shading saves frames, ensures that lighting is calculated just once per fragment.

<img width="1912" height="1000" alt="Screenshot 2026-12-23 013506" src="https://github.com/user-attachments/assets/af6194a7-ebce-4fde-832e-136f5b80c4e3" />

Implemented Screen-Space Ambient Occlusion

<img width="1912" height="999" alt="Screenshot 2026-12-23 013533" src="https://github.com/user-attachments/assets/e526920b-d453-44fc-893c-4208128755bd" />

### Known Issues
Without the hardware Multi-sample Anti-aliasing, the swaying of the grass results in a heavy shimmer, along with horrible artifacts and noise.

https://github.com/user-attachments/assets/b62db1e4-6c01-4784-bd85-6e8bb7723fe1

I added an extra anti-aliasing pass using FXAA, but this only made the shimmer worse. MSAA would probably work better for this, but it would be much more expensive. I plan to implement this next. 
