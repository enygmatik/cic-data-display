# hmi_dashboard: our addition to CFW

A page for CFW made of BMW's own elements: up to three icons, a picture and a list with up to four columns. Any app can use it and choose the parts it needs. `hmi_page`, `hmi_screen` and the apps that use them stay as they are.

It is written as a change to CFW 0.12.4, [`cfw/hmi_dashboard.patch`](../cfw/hmi_dashboard.patch), with its tests, examples and guide, ready to be proposed to the author. The author can change every name and number. **It has not run in a car yet.** The [bench checks](bench.md#live-data-with-icons-and-a-picture) say what to look at.

![Live Data with three icons, an engine and a list with two columns](images/dashboard-page.png)

## Which elements of BMW it uses

`hmi_dashboard` is not built on `hmi_page`. Both are pages in `slot.xml` made from the same BMW element, `toolbarHmiState`: a screen with a bar for icons.

| On the screen | BMW's element |
|---|---|
| The page | `toolbarHmiState`, state 70. `hmi_page` is state 30. |
| Icons | `button` in its `toolbarComponents` |
| Picture | `image` |
| Names and values | `list` with a table |

BMW's software creates these elements, draws them, and handles the controller. CFW gives them texts, rows and pictures, and only when one changes. The page has 12 lists, for three layouts with one to four columns, and shows one of them. If the page is slow to open in the car, that is the first thing to reduce.

## The parts

| Part | What an app chooses | Left out |
|---|---|---|
| Title | Text | Empty title |
| Icons, 0 to 3 | Name and picture of each | No icon |
| Picture | A PNG, 290 × 300 | Its place stays empty |
| Layout | `PICTURE_LEFT`, `PICTURE_RIGHT` or `LIST`, a list over the whole width | Picture on the left |
| Columns | 1 to 4. The first is aligned left, the others right | One |

## The functions

```c
CicFwHmiDashboardV1 page = {
    .struct_size = sizeof page, .title = "Engine", .columns = 2,
    .icon = {{"Engine", engine_icon}, {"Air and fuel", air_icon}, {"Filter", filter_icon}},
    .picture = engine_picture,
};
host->hmi_dashboard(host->ctx, &page);                                  /* open, or change the open page */
host->hmi_dashboard_image(host->ctx, CICFW_DASH_PICTURE, &red_engine);  /* one picture, also from rows() */
```

- An app checks the capability `CICFW_HOST_CAP_HMI_DASHBOARD` first. Without it, it shows a normal list.
- `rows()` stays as it is. A tab starts the next column: `"Coolant\t92 °C"`. A row has 63 bytes for all columns together.
- Pushing an icon arrives as `CICFW_HMI_TOOL1` to `TOOL3`, pushing a row as `select(row)`, as with `hmi_page`.
- Isolated apps have `cfw_hmi_dashboard` and `cfw_hmi_dashboard_image`.

The guide with the sizes, the rules and the ids is part of the patch, in CFW's file on BMW pages, `bmw-page.md`.

## How it behaves

- **All or nothing.** CFW checks the whole page first. If a value is wrong, it returns -1, writes the reason to its log and leaves the screen as it was.
- **CFW copies the pictures**, up to 64 KB each, so an app cannot free one that BMW still uses. It keeps up to 32 different ones (1 MB) until the CIC restarts.
- **Only changes are sent** for icons, pictures and layout, to keep the CIC fast.
- **Nothing is left over** from another app: each app has its own copy of the page.

## Differences from the first definition

| Dropped | Why |
|---|---|
| Free positions, sizes, column widths and alignment | The widths of columns are texts, and it is not known how to send a text setting to BMW while the CIC runs. The page file has a ready list for each layout and number of columns instead, and CFW shows one of them. |
| A line of text above the list | It would need a second set of lists. The first row can do the same. |
| BMW's own pictures by number | Not needed for a first version |
| The *Options* menu | It belongs to `hmi_screen`, and is not tried here |

## What changes in CFW

| Part | Change |
|---|---|
| `slot.xml`, on the hard disk | The new page |
| `runtime.so`, on the hard disk | The two functions, the columns and the checks |
| `cicfw-app`, on the hard disk | The two functions for isolated apps |
| `CFW.so`, in the flash memory | It also reports when the page is in front or covered |
| Tests, examples, guide, changelog | For all of the above |

Our stick takes only the first two. The flash memory gets the author's own files, because a mistake there is the hardest to repair. The page works without the other two, with one limit: CFW does not tell the app that the driver left the page with MENU. The app therefore stops reading the engine half an hour after the last push, unless an alert is set.
