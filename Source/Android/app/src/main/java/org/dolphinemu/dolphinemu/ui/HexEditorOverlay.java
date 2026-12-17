
package org.dolphinemu.dolphinemu.ui;

import android.app.AlertDialog;
import android.content.Context;
import android.graphics.Color;
import android.graphics.Typeface;
import android.text.InputType;
import android.view.Gravity;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import org.dolphinemu.dolphinemu.NativeLibrary;

public final class HexEditorOverlay extends LinearLayout
{
  private static final int RAM = 0;
  private static final int EXRAM = 1;
  private static final int BYTES_PER_ROW = 4;
  private static final int ROWS_VISIBLE = 8;
  private static final long REFRESH_DELAY = 250;

  private final TextView mRamDisplay;
  private final TextView mExramDisplay;
  private final TextView mStatus;
  private final TextView mResult;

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
    setPadding(dp(4), dp(4), dp(4), dp(4));
    setBackgroundColor(Color.argb(235, 12, 14, 18));
    setElevation(dp(12));

    TextView title = makeText("ANGARD HEX", 9, Color.WHITE);
    title.setTypeface(Typeface.DEFAULT_BOLD);
    addView(title);

    mStatus = makeText("WAITING", 7, Color.LTGRAY);
    addView(mStatus);

    mResult = makeText("READY", 7, Color.YELLOW);
    addView(mResult);

    addMemorySection("RAM", RAM);

    mRamDisplay = makeText("", 7, Color.rgb(100, 220, 255));
    addMemoryDisplay(mRamDisplay);

    addMemorySection("EXRAM", EXRAM);

    mExramDisplay = makeText("", 7, Color.rgb(255, 190, 100));
    addMemoryDisplay(mExramDisplay);

    mHandler.post(mRefreshRunnable);
  }

  private int dp(int value)
  {
    return (int) (value * getResources().getDisplayMetrics().density + 0.5f);
  }

  private TextView makeText(String value, int size, int color)
  {
    TextView text = new TextView(getContext());
    text.setText(value);
    text.setTextSize(size);
    text.setTextColor(color);
    text.setTypeface(Typeface.MONOSPACE);
    text.setIncludeFontPadding(false);
    return text;
  }

  private void addMemorySection(String name, int region)
  {
    LinearLayout header = new LinearLayout(getContext());
    header.setOrientation(HORIZONTAL);
    header.setGravity(Gravity.CENTER_VERTICAL);

    TextView label = makeText(name, 8, Color.WHITE);
    label.setTypeface(Typeface.DEFAULT_BOLD);

    header.addView(label, new LayoutParams(
            0, LayoutParams.WRAP_CONTENT, 1));

    addButton(header, "E", () -> showEditDialog(region));
    addButton(header, "<", () ->
            changeOffset(region, -ROWS_VISIBLE * BYTES_PER_ROW));
    addButton(header, ">", () ->
            changeOffset(region, ROWS_VISIBLE * BYTES_PER_ROW));
    addButton(header, "G", () -> showAddressDialog(region));

    addView(header);
  }

  private void addButton(LinearLayout parent, String text, Runnable action)
  {
    TextView button = makeText(text, 8, Color.GREEN);
    button.setPadding(dp(3), dp(3), dp(3), dp(3));
    button.setOnClickListener(v -> action.run());
    parent.addView(button);
  }

  private void addMemoryDisplay(TextView display)
  {
    ScrollView scroll = new ScrollView(getContext());
    scroll.setFillViewport(false);
    scroll.setVerticalScrollBarEnabled(true);

    display.setTextIsSelectable(false);
    display.setPadding(0, dp(2), 0, dp(3));
    display.setOnClickListener(v -> showEditDialog(
            display == mRamDisplay ? RAM : EXRAM));

    scroll.addView(display);

    LayoutParams params = new LayoutParams(
            LayoutParams.MATCH_PARENT, dp(78));

    addView(scroll, params);
  }

  private void changeOffset(int region, int amount)
  {
    long size = NativeLibrary.GetMemoryRegionSize(region);

    if (size <= 0)
    {
      mResult.setText("NO MEMORY");
      return;
    }

    if (region == RAM)
      mRamOffset = clampOffset(mRamOffset + amount, size);
    else
      mExramOffset = clampOffset(mExramOffset + amount, size);

    refreshMemory();
  }

  private int clampOffset(int offset, long size)
  {
    long maxOffset = Math.max(
            0, size - BYTES_PER_ROW * ROWS_VISIBLE);

    return (int) Math.max(0, Math.min(offset, maxOffset));
  }

  private long parseHex(String value)
  {
    String cleaned = value.trim();

    if (cleaned.startsWith("0x") || cleaned.startsWith("0X"))
      cleaned = cleaned.substring(2);

    if (cleaned.isEmpty())
      throw new NumberFormatException();

    return Long.parseLong(cleaned, 16);
  }

  private void showAddressDialog(int region)
  {
    EditText input = new EditText(getContext());
    input.setSingleLine(true);
    input.setInputType(InputType.TYPE_CLASS_TEXT);
    input.setHint("Hex address");

    new AlertDialog.Builder(getContext())
            .setTitle("Go to address")
            .setView(input)
            .setNegativeButton("Cancel", null)
            .setPositiveButton("Go", (dialog, which) ->
            {
              try
              {
                long address = parseHex(input.getText().toString());
                long size = NativeLibrary.GetMemoryRegionSize(region);

                if (address < 0 || address >= size ||
                        address > Integer.MAX_VALUE)
                {
                  mResult.setText("BAD ADDRESS");
                  return;
                }

                if (region == RAM)
                  mRamOffset = (int) address;
                else
                  mExramOffset = (int) address;

                mResult.setText("ADDRESS OK");
                refreshMemory();
              }
              catch (Exception e)
              {
                mResult.setText("INVALID ADDRESS");
              }
            })
            .show();
  }

  private void showEditDialog(int region)
  {
    EditText input = new EditText(getContext());
    input.setSingleLine(true);
    input.setInputType(InputType.TYPE_CLASS_TEXT);
    input.setHint("Address Byte: 1000 FF");

    new AlertDialog.Builder(getContext())
            .setTitle(region == RAM ? "Edit RAM" : "Edit EXRAM")
            .setMessage("Enter a hexadecimal address and byte.")
            .setView(input)
            .setNegativeButton("Cancel", null)
            .setPositiveButton("Write", (dialog, which) ->
            {
              try
              {
                String[] parts = input.getText().toString()
                        .trim().split("\\s+");

                if (parts.length != 2)
                  throw new IllegalArgumentException();

                long address = parseHex(parts[0]);
                long value = parseHex(parts[1]);
                long size = NativeLibrary.GetMemoryRegionSize(region);

                if (address < 0 || address >= size ||
                        address > Integer.MAX_VALUE ||
                        value < 0 || value > 255)
                {
                  mResult.setText("INVALID WRITE");
                  return;
                }

                boolean success = NativeLibrary.WriteMemoryRegionByte(
                        region, (int) address, (int) value);

                if (!success)
                {
                  mResult.setText("WRITE FAILED");
                  return;
                }

                byte[] check = NativeLibrary.ReadMemoryRegion(
                        region, (int) address, 1);

                if (check == null || check.length != 1)
                {
                  mResult.setText("READBACK FAILED");
                  return;
                }

                int actual = check[0] & 0xFF;

                if (actual == (int) value)
                  mResult.setText("WRITE VERIFIED");
                else
                  mResult.setText("MISMATCH");

                refreshMemory();
              }
              catch (Exception e)
              {
                mResult.setText("INVALID INPUT");
              }
            })
            .show();
  }

  private void refreshMemory()
  {
    if (!NativeLibrary.IsRunningAndStarted())
    {
      mStatus.setText("WAITING");
      mRamDisplay.setText("");
      mExramDisplay.setText("");
      return;
    }

    try
    {
      long ramSize = NativeLibrary.GetMemoryRegionSize(RAM);
      long exramSize = NativeLibrary.GetMemoryRegionSize(EXRAM);

      // RAM is required. EXRAM is optional.
      if (ramSize <= 0)
      {
        mStatus.setText("RAM UNAVAILABLE");
        mRamDisplay.setText("");
        mExramDisplay.setText("");
        return;
      }

      mRamOffset = clampOffset(mRamOffset, ramSize);
      mRamDisplay.setText(formatMemory(RAM, mRamOffset));

      if (exramSize > 0)
      {
        mExramOffset = clampOffset(mExramOffset, exramSize);
        mExramDisplay.setText(formatMemory(EXRAM, mExramOffset));
        mStatus.setText("LIVE RAM+EX");
      }
      else
      {
        mExramDisplay.setText("NOT PRESENT");
        mStatus.setText("LIVE RAM ONLY");
      }
    }
    catch (Exception e)
    {
      mStatus.setText("MEMORY ERROR");
    }
  }

  private String formatMemory(int region, int offset)
  {
    byte[] data = NativeLibrary.ReadMemoryRegion(
            region, offset, BYTES_PER_ROW * ROWS_VISIBLE);

    if (data == null)
      return "READ FAILED";

    StringBuilder output = new StringBuilder();

    for (int row = 0; row < data.length; row += BYTES_PER_ROW)
    {
      output.append(String.format("%08X ", offset + row));

      int end = Math.min(row + BYTES_PER_ROW, data.length);

      for (int i = row; i < end; i++)
        output.append(String.format("%02X ", data[i] & 0xFF));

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
