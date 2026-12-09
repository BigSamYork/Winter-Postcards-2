#!/usr/bin/env python3
"""
Winter Postcards Motion Study Capture Tool

Renders a postcard at high FPS and composites frames into a study sheet
for motion validation (blade contact, spacing, timing, etc).

Usage:
  python capture_motion.py --postcard 1 --frames 96 --style stylised --output skating-rev01.png
  python capture_motion.py --all --style miniature
"""

import argparse
import subprocess
import os
import sys
from pathlib import Path

def capture_postcard(postcard_num: int, frame_count: int, style: str, output_dir: str):
    """
    Render a single postcard and save frame sequence.
    
    Args:
        postcard_num: Postcard ID (1-41)
        frame_count: Number of frames to capture
        style: 'stylised' or 'miniature'
        output_dir: Directory to save frames
    """
    os.makedirs(output_dir, exist_ok=True)
    
    print(f"Capturing postcard {postcard_num} ({style}) for {frame_count} frames...")
    
    # Build a temporary config file for the app
    config = f"""
    postcard={postcard_num}
    style={'rev01' if style == 'stylised' else 'rev02'}
    fps=60
    capture_mode=true
    output_dir={output_dir}
    """
    
    config_file = Path(output_dir) / f"config_{postcard_num}.txt"
    with open(config_file, 'w') as f:
        f.write(config)
    
    # TODO: Call the actual renderer with these parameters
    # For now, this is a placeholder for the full implementation
    print(f"  → Would render frames to {output_dir}/frame_*.png")

def composite_study_sheet(input_dir: str, output_file: str, frames_per_row: int = 12):
    """
    Composite individual frames into a study sheet.
    
    Args:
        input_dir: Directory containing frame_0.png, frame_1.png, ...
        output_file: Output PNG filename
        frames_per_row: Frames per row in composite
    """
    print(f"Compositing frames into {output_file}...")
    
    # Count frames
    frames = sorted(Path(input_dir).glob("frame_*.png"))
    if not frames:
        print(f"  ERROR: No frames found in {input_dir}")
        return False
    
    print(f"  Found {len(frames)} frames")
    
    # TODO: Use PIL to composite frames into a grid
    # For now, placeholder
    print(f"  → Would composite {len(frames)} frames into {output_file}")
    return True

def annotate_contacts(study_sheet: str, output_file: str):
    """
    Add contact point annotations (blade/ice, sole plant) to study sheet.
    
    Args:
        study_sheet: Input study sheet PNG
        output_file: Annotated output PNG
    """
    print(f"Annotating contacts on {os.path.basename(study_sheet)}...")
    
    # TODO: Use PIL to draw circles and angle measurements
    # Green: blade/ice contact points
    # Blue: sole plant points
    # Red: center of mass
    
    print(f"  → Would add contact annotations to {output_file}")

def validate_timing(study_sheet: str, expected_duration: float = None):
    """
    Validate motion timing from study sheet.
    
    Args:
        study_sheet: PNG study sheet
        expected_duration: Expected duration in seconds (optional)
    """
    print(f"Validating timing on {os.path.basename(study_sheet)}...")
    
    # TODO: Analyze frame-by-frame motion deltas, check for pops/jitter
    
    if expected_duration:
        print(f"  Expected duration: {expected_duration} sec")
        print(f"  → Would measure actual duration from frame deltas")
    else:
        print(f"  → Would detect motion discontinuities (pops)")

def main():
    parser = argparse.ArgumentParser(description="Winter Postcards Motion Study Capture")
    parser.add_argument("--postcard", type=int, help="Postcard ID (1-41)")
    parser.add_argument("--frames", type=int, default=96, help="Number of frames to capture")
    parser.add_argument("--style", choices=["stylised", "miniature"], default="stylised",
                        help="Rendering style")
    parser.add_argument("--output", help="Output filename")
    parser.add_argument("--all", action="store_true", help="Capture all 41 postcards")
    parser.add_argument("--validate", help="Validate motion from existing study sheet")
    parser.add_argument("--output-dir", default="motion-studies", help="Output directory")
    
    args = parser.parse_args()
    
    if args.validate:
        validate_timing(args.validate)
        return 0
    
    if args.all:
        # Capture all 41 postcards
        for pc in range(1, 42):
            for style in ["stylised", "miniature"]:
                output_dir = Path(args.output_dir) / f"postcard_{pc:02d}_{style}"
                capture_postcard(pc, args.frames, style, str(output_dir))
                composite_study_sheet(str(output_dir), 
                                     f"motion-studies/study_{pc:02d}_{style}.png")
        
        print("All 41 postcards captured!")
        return 0
    
    if args.postcard:
        # Capture single postcard
        output_dir = Path(args.output_dir) / f"postcard_{args.postcard:02d}_{args.style}"
        capture_postcard(args.postcard, args.frames, args.style, str(output_dir))
        
        output_file = args.output or f"study_{args.postcard:02d}_{args.style}.png"
        if composite_study_sheet(str(output_dir), output_file):
            # Optionally annotate
            annotated = output_file.replace(".png", "_annotated.png")
            annotate_contacts(output_file, annotated)
            validate_timing(annotated)
        
        return 0
    
    parser.print_help()
    return 1

if __name__ == "__main__":
    sys.exit(main())
