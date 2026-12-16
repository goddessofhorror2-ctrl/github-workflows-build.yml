package org.dolphinemu.dolphinemu.ui;

import android.app.AlertDialog;
import android.content.Context;
import android.graphics.Color;
import android.graphics.Typeface;
import android.text.InputType;
import android.view.Gravity;
import android.view.View;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import org.dolphinemu.dolphinemu.NativeLibrary;

public final class HexEditorOverlay extends LinearLayout
{
  private static final int RAM = 0;
  private static final int EXRAM = 1;
  private static final int BYTES_PER_ROW = 16;
  private static final int ROWS_VISIBLE = 8;
  private static final long REFRESH_DELAY = 250;

  private final TextView mRamDisplay;
  private final TextView mExramDisplay;
  private final TextView mStatus;

  private int mRamOffset = 0;
  private int mExramOffset = 0;

  private final android.os.Handler mHandler =
          new android.os.Handler(android.os.Looper.getMainLooper());

  private final Runnable mRefreshRunnable = new Runnable()
  {
    @Override
    public void run()
    {
      refreshMemory();
      mHandler.postDelayed(this, REFRESH_DELAY);
    }
  };

  public HexEditorOverlay(Context context)
  {
    super(context);

    setOrientation(VERTICAL);
    setGravity(Gravity.TOP);
    setPadding(8, 8, 8, 8);
    setBackgroundColor(Color.argb(225, 12, 14, 18));

    setElevation(12);

    TextView title = makeText("ANGARD LIVE HEX EDITOR", 14, Color.WHITE);
    title.setTypeface(Typeface.DEFAULT_BOLD);
    addView(title);

    mStatus = makeText("Connecting to emulator memory...", 10, Color.LTGRAY);
    addView(mStatus);

    addMemorySection("RAM", RAM);

    mRamDisplay = makeText("", 10, Color.rgb(100, 220, 255));
    addMemoryDisplay(mRamDisplay, RAM);

    addMemorySection("EXRAM", EXRAM);

    mExramDisplay = makeText("", 10, Color.rgb(255, 190, 100));
    addMemoryDisplay(mExramDisplay, EXRAM);

    mHandler.post(mRefreshRunnable);
  }

  private TextView makeText(String value, int size, int color)
  {
    TextView text = new TextView(getContext());
    text.setText(value);
    text.setTextSize(size);
    text.setTextColor(color);
    text.setTypeface(Typeface.MONOSPACE);
    return text;
  }

  private void addMemorySection(String name, int region)
  {
    LinearLayout header = new LinearLayout(getContext());
    header.setOrientation(HORIZONTAL);
    header.setGravity(Gravity.CENTER_VERTICAL);

    TextView label = makeText(name, 12, Color.WHITE);
    label.setTypeface(Typeface.DEFAULT_BOLD);

    header.addView(label, new LayoutParams(0,
            LayoutParams.WRAP_CONTENT, 1));

    TextView previous = makeText("◀", 14, Color.WHITE);
    previous.setPadding(8, 4, 8, 4);
    previous.setOnClickListener(v -> changeOffset(region, -ROWS_VISIBLE * BYTES_PER_ROW));
    header.addView(previous);

    TextView next = makeText("▶", 14, Color.WHITE);
    next.setPadding(8, 4, 8, 4);
    next.setOnClickListener(v -> changeOffset(region, ROWS_VISIBLE * BYTES_PER_ROW));
    header.addView(next);

    TextView address = makeText("GO", 11, Color.YELLOW);
    address.setPadding(8, 4, 8, 4);
    address.setOnClickListener(v -> showAddressDialog(region));
    header.addView(address);

    addView(header);
  }

  private void addMemoryDisplay(TextView display, int region)
  {
    ScrollView scroll = new ScrollView(getContext());
    scroll.setFillViewport(false);
    scroll.setVerticalScrollBarEnabled(true);

    display.setTextIsSelectable(false);
    display.setPadding(0, 4, 0, 8);
    display.setOnClickListener(v -> showEditDialog(region));

    scroll.addView(display);

    LayoutParams params = new LayoutParams(
            LayoutParams.MATCH_PARENT, 110);
    addView(scroll, params);
  }

  private void changeOffset(int region, int amount)
  {
    long size = NativeLibrary.GetMemoryRegionSize(region);
    if (size <= 0)
      return;

    if (region == RAM)
    {
      mRamOffset = clampOffset(mRamOffset + amount, size);
    }
    else
    {
      mExramOffset = clampOffset(mExramOffset + amount, size);
    }

    refreshMemory();
  }

  private int clampOffset(int offset, long size)
  {
    long maxOffset = Math.max(0, size - BYTES_PER_ROW * ROWS_VISIBLE);
    return (int) Math.max(0, Math.min(offset, maxOffset));
  }

  private void showAddressDialog(int region)
  {
    EditText input = new EditText(getContext());
    input.setSingleLine(true);
    input.setInputType(InputType.TYPE_CLASS_TEXT);
    input.setHint("Hex address, e.g. 00001000");

    new AlertDialog.Builder(getContext())
            .setTitle("Go to address")
            .setView(input)
            .setNegativeButton("Cancel", null)
            .setPositiveButton("Go", (dialog, which) ->
            {
              try
              {
                int address = (int) Long.parseLong(
                        input.getText().toString().replace("0x", ""), 16);

                if (address < 0)
                  return;

                if (region == RAM)
                  mRamOffset = address;
                else
                  mExramOffset = address;

                refreshMemory();
              }
              catch (NumberFormatException ignored)
              {
                mStatus.setText("Invalid hexadecimal address");
              }
            })
            .show();
  }

  private void showEditDialog(int region)
  {
    EditText input = new EditText(getContext());
    input.setSingleLine(true);
    input.setInputType(InputType.TYPE_CLASS_TEXT);
    input.setHint("Address and byte: 00001000 FF");

    new AlertDialog.Builder(getContext())
            .setTitle("Edit memory byte")
            .setMessage("Enter a hexadecimal address followed by a byte value.")
            .setView(input)
            .setNegativeButton("Cancel", null)
            .setPositiveButton("Write", (dialog, which) ->
            {
              try
              {
                String[] parts = input.getText().toString().trim().split("\\s+");
                if (parts.length != 2)
                  throw new IllegalArgumentException();

                int address = (int) Long.parseLong(
                        parts[0].replace("0x", ""), 16);
                int value = Integer.parseInt(
                        parts[1].replace("0x", ""), 16);

                long size = NativeLibrary.GetMemoryRegionSize(region);

                if (address < 0 || address >= size || value < 0 || value > 255)
                  throw new IllegalArgumentException();

                boolean success = NativeLibrary.WriteMemoryRegionByte(
                        region, address, value);

                mStatus.setText(success ? "Byte written successfully" :
                        "Memory write failed");

                refreshMemory();
              }
              catch (Exception ignored)
              {
                mStatus.setText("Invalid address or byte value");
              }
            })
            .show();
  }

  private void refreshMemory()
  {
    if (!NativeLibrary.IsRunningAndStarted())
    {
      mStatus.setText("Waiting for game...");
      mRamDisplay.setText("");
      mExramDisplay.setText("");
      return;
    }

    try
    {
      long ramSize = NativeLibrary.GetMemoryRegionSize(RAM);
      long exramSize = NativeLibrary.GetMemoryRegionSize(EXRAM);

      if (ramSize <= 0 || exramSize <= 0)
      {
        mStatus.setText("Memory unavailable");
        return;
      }

      mRamOffset = clampOffset(mRamOffset, ramSize);
      mExramOffset = clampOffset(mExramOffset, exramSize);

      mRamDisplay.setText(formatMemory(RAM, mRamOffset));
      mExramDisplay.setText(formatMemory(EXRAM, mExramOffset));

      mStatus.setText("LIVE  |  RAM: " + ramSize +
              " bytes  |  EXRAM: " + exramSize + " bytes");
    }
    catch (Exception e)
    {
      mStatus.setText("Memory read error");
    }
  }

  private String formatMemory(int region, int offset)
  {
    byte[] data = NativeLibrary.ReadMemoryRegion(
            region, offset, BYTES_PER_ROW * ROWS_VISIBLE);

    if (data == null)
      return "Memory read unavailable";

    StringBuilder output = new StringBuilder();

    for (int row = 0; row < data.length; row += BYTES_PER_ROW)
    {
      output.append(String.format("%08X  ", offset + row));

      int end = Math.min(row + BYTES_PER_ROW, data.length);

      for (int i = row; i < end; i++)
      {
        output.append(String.format("%02X ", data[i] & 0xFF));
      }

      output.append('\n');
    }

    return output.toString();
  }

  public void stopRefreshing()
  {
    mHandler.removeCallbacks(mRefreshRunnable);
  }

  public void startRefreshing()
  {
    mHandler.removeCallbacks(mRefreshRunnable);
    mHandler.post(mRefreshRunnable);
  }
                    }
