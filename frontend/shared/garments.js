// =========================================================
// GarmentsOMS: what a buyer can choose in the Design Studio
// (garments, fabrics, colours, print methods, print positions, sizes).
// Used by the Design Studio and by every page that shows an inquiry.
// The ids must match backend/buyer/BuyerService.cpp.
// =========================================================

// isPant: worn on the legs, so it uses waist sizes and leg print positions
// focus:  how far down the photo the garment sits (%), so wide boxes show the garment, not the face
const GARMENTS = {
  tshirt:     { label: "T-Shirt",    note: "Crew neck, short sleeve",  photo: "/assets/images/studio-tshirt.jpg", focus: 50 },
  polo:       { label: "Polo",       note: "Collar with buttons",      photo: "/assets/images/studio-polo.jpg", focus: 72 },
  shirt:      { label: "Shirt",      note: "Button-down, long sleeve", photo: "/assets/images/studio-shirt.jpg", focus: 55 },
  hoodie:     { label: "Hoodie",     note: "Hood and front pocket",    photo: "/assets/images/studio-hoodie.jpg", focus: 68 },
  sweatshirt: { label: "Sweatshirt", note: "Crew neck, long sleeve",   photo: "/assets/images/studio-sweatshirt.jpg", focus: 78 },
  jacket:     { label: "Jacket",     note: "Full front, lined",        photo: "/assets/images/studio-jacket.jpg", focus: 62 },
  pant:       { label: "Pant",       note: "Straight leg, waist sizes", photo: "/assets/images/studio-pant.jpg", focus: 60, isPant: true },
  shorts:     { label: "Shorts",     note: "Knee length, waist sizes", photo: "/assets/images/studio-shorts.jpg", focus: 72, isPant: true },
};

const FABRICS = [
  { id: "cotton",      label: "100% Cotton",       note: "Soft and breathable · 180 GSM" },
  { id: "cotton_poly", label: "Cotton-Poly Blend", note: "Less shrinking, easy care · 200 GSM" },
  { id: "polyester",   label: "Polyester",         note: "Light, quick-dry, sporty · 150 GSM" },
  { id: "fleece",      label: "Fleece",            note: "Warm, brushed inside · 320 GSM" },
];

const COLORS = [
  { name: "White",      hex: "#ffffff" },
  { name: "Black",      hex: "#000000" },
  { name: "Grey",       hex: "#808080" },
  { name: "Navy Blue",  hex: "#000080" },
  { name: "Red",        hex: "#ff0000" },
  { name: "Brown",      hex: "#8b4513" },
  { name: "Beige",      hex: "#f5f5dc" },
];

// How the artwork is put on the garment. "from" is the lowest price per position in taka
// (the real price comes from the server: backend/buyer/Pricing.cpp).
const PRINT_METHODS = [
  { id: "none",          label: "No print",      from: "",
    about: "Plain garment, nothing printed." },
  { id: "screen_print",  label: "Screen print",  from: "from ৳8",
    about: "Ink pushed through a mesh screen. Bright and long-lasting. Best for 100+ pieces." },
  { id: "embroidery",    label: "Embroidery",    from: "from ৳18",
    about: "Stitched with thread. Premium, raised look. Best for logos and short text." },
  { id: "heat_transfer", label: "Heat transfer", from: "from ৳20",
    about: "Printed film pressed on with heat. Full colour, photos. Best for small orders." },
];

// Where on the garment, and the biggest print that fits there.
// Tops and pants/shorts have different positions.
const POSITIONS = [
  { id: "left_chest",   label: "Left chest",   area: "up to 10 × 10 cm", for: "top" },
  { id: "front_center", label: "Front centre", area: "up to 28 × 35 cm", for: "top" },
  { id: "back_center",  label: "Back centre",  area: "up to 30 × 40 cm", for: "top" },
  { id: "sleeve",       label: "Sleeve",       area: "up to 8 × 30 cm",  for: "top" },
  { id: "front_thigh",  label: "Front thigh",  area: "up to 12 × 20 cm", for: "pant" },
  { id: "back_pocket",  label: "Back pocket",  area: "up to 10 × 10 cm", for: "pant" },
  { id: "side_leg",     label: "Side of leg",  area: "up to 6 × 30 cm",  for: "pant" },
];

// Tops use letter sizes; pants use waist size in inches
const TOP_SIZES  = ["XS", "S", "M", "L", "XL", "2XL", "3XL"];
const PANT_SIZES = ["28", "30", "32", "34", "36", "38", "40"];
const BIG_SIZES  = ["2XL", "3XL", "38", "40"];   // these use more fabric

const MIN_ORDER = 50;            // pieces
const MIN_DELIVERY_DAYS = 14;    // fastest delivery
const RUSH_BEFORE_DAYS = 30;     // sooner than this costs extra

// What fits the chosen garment
function positionsFor(garmentId) {
  const kind = GARMENTS[garmentId].isPant ? "pant" : "top";
  return POSITIONS.filter((p) => p.for === kind);
}
function sizesFor(garmentId) {
  return GARMENTS[garmentId].isPant ? PANT_SIZES : TOP_SIZES;
}

// Style for a garment photo in a wide box: keep the garment in view
function photoFocus(garmentId) {
  const garment = GARMENTS[garmentId];
  return garment ? `object-position:center ${garment.focus}%` : "";
}

// Money in taka, written the Bangladeshi way: ৳1,23,456.50
function taka(value) {
  return "৳" + Number(value).toLocaleString("en-IN", { minimumFractionDigits: 2, maximumFractionDigits: 2 });
}

// Name for an id, e.g. labelOf(FABRICS, "fleece") -> "Fleece"
function labelOf(list, id) {
  const found = list.find((item) => item.id === id);
  return found ? found.label : id;
}
