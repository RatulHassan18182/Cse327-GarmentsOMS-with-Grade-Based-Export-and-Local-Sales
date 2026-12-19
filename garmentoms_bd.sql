-- =====================================================================
-- GarmentOMS BD - full database: schema v27 + all data (exported 2026-12-06)
-- =====================================================================
-- One file sets up everything: it creates the garmentoms_bd database, all 51
-- tables, and fills them with the project's data (users, buyers, inquiries,
-- orders, production, grading, shop orders, invoices, notifications ...).
--
--   mysql -uroot < garmentoms_bd.sql
--
-- WARNING: importing it REPLACES the tables of an existing garmentoms_bd
-- database with the data in this file (each table is dropped and re-created).
--
-- Every account's password is: garments123
-- The data contains real email addresses and password hashes: don't publish
-- this file (e.g. on GitHub) without replacing them.
--
-- Schema change history (for upgrading an older database by hand):
--   GarmentOMS BD - schema v29
--   Changes in v29 (Adapter pattern: buyer prices in dollars, 2026-12-12):
--     * exchange_rates: one row (id 1), usd_to_bdt = how many taka one US dollar is worth.
--       The admin changes it on Settings; the Design Studio shows prices in BDT and USD.
--     Existing database:  CREATE TABLE exchange_rates (id INT NOT NULL PRIMARY KEY,
--       usd_to_bdt DECIMAL(10,2) NOT NULL CHECK (usd_to_bdt > 0));
--                         INSERT INTO exchange_rates VALUES (1, 122.00);
--   GarmentOMS BD - schema v28 (matches the project report's ER diagram)
--   MySQL 8.0.16+ required (CHECK constraints are enforced).
--   Changes in v28 (surplus-shop email opt-out, 2026-12-10):
--     * users: shop_emails, "Email me about new surplus products" on the My account page
--       (on by default; off = the Observer pattern unregisters the user).
--     Existing database:  ALTER TABLE users ADD COLUMN shop_emails BOOLEAN NOT NULL DEFAULT TRUE AFTER photo;
--     (In this file the column is added right after the users data, because the data rows above it
--      were exported before v28.)
--   Changes in v4 (for the register feature):
--     * users: added phone and address (the register form collects them for every user).
--     * admin seed: real password hash instead of a placeholder (password: Admin@123, change it after first login).
--   Changes in v5 (for the login feature):
--     * sessions: one row per logged-in browser (the cookie holds a random token; only its SHA-256 is stored).
--   Changes in v27 (profile pictures):
--     * users: photo, the profile picture (small JPEG/PNG data URL, optional).
--     * buyers: contact_person removed (the contact person is the buyer's own account name).
--     Existing database:  ALTER TABLE users ADD COLUMN photo MEDIUMTEXT NULL AFTER address;
--                         ALTER TABLE buyers DROP COLUMN contact_person;
--   Changes in v26 (design studio):
--     * inquiry_designs: design_file and design_file_name, the buyer's own full design (PNG/JPEG/PDF, optional).
--     Existing database:  ALTER TABLE inquiry_designs ADD COLUMN design_file MEDIUMTEXT NULL,
--       ADD COLUMN design_file_name VARCHAR(120) NULL;
--   Changes in v25 (logic fixes):
--     * purchase_orders: status 'Cancelled' (the merchandiser can cancel an order before it ships),
--       cancel_reason and cancelled_at. Its finished pieces go to the surplus shop.
--     Existing database:  ALTER TABLE purchase_orders MODIFY COLUMN status ENUM('Inquiry','Confirmed','Sampling',
--       'In Production','Inspected','Shipped','Closed','Cancelled') NOT NULL DEFAULT 'Inquiry',
--       ADD COLUMN cancel_reason VARCHAR(255) NULL AFTER status, ADD COLUMN cancelled_at DATETIME NULL AFTER cancel_reason;
--   Changes in v24 (admin portal):
--     * users.approval_status: staff who register (Merchandiser, Store Officer, QC Inspector,
--       Production Manager) wait until the admin approves them. Buyers and customers are Approved at once.
--     * production_lines.is_active: the admin can switch a line off (it is no longer offered for new plans).
--     * admin_log: what the admin did (approved an account, changed a grade price...), who and when.
--     Existing database:  ALTER TABLE users ADD COLUMN approval_status ENUM('Approved','Waiting') NOT NULL
--       DEFAULT 'Approved' AFTER is_active;
--       ALTER TABLE production_lines ADD COLUMN is_active BOOLEAN NOT NULL DEFAULT TRUE;
--       then CREATE TABLE admin_log (below, after notifications).
--   Changes in v23 (feedback round):
--     * quotations.valid_until is now a DATETIME: a quotation is valid for 24 hours after it is sent.
--     * po_items.extra_qty: spare pieces made on top of the order (5% per size, 5 to 10) so that faulty
--       pieces don't leave the buyer short. Spare A1 pieces left after shipping are sold in the surplus shop.
--     * export_payments.from_account: the buyer's account the money came from (only the last 4 digits).
--     Existing database:  ALTER TABLE quotations MODIFY COLUMN valid_until DATETIME NULL;
--       ALTER TABLE po_items ADD COLUMN extra_qty INT NOT NULL DEFAULT 0 AFTER quantity, ADD CHECK (extra_qty >= 0);
--       ALTER TABLE export_payments ADD COLUMN from_account VARCHAR(40) NULL AFTER bank_name;
--   Changes in v22 (notifications):
--     * notifications: more event types, title (short headline), link (the page to open), and an index
--       for each user's unread list.
--     Existing database:  ALTER TABLE notifications MODIFY COLUMN event_type ENUM('STAGE_CHANGE','DEADLINE_MISSED',
--       'GRADE_ASSIGNED','LOW_STOCK','ORDER_STATUS','GENERAL','INQUIRY','QUOTATION','SAMPLE','MATERIALS','INVOICE',
--       'PAYMENT','SHOP_ORDER') NOT NULL DEFAULT 'GENERAL', ADD COLUMN title VARCHAR(120) NOT NULL DEFAULT '' AFTER event_type,
--       ADD COLUMN link VARCHAR(255) NULL AFTER message, ADD INDEX idx_notifications_user (user_id, is_read, created_at);
--   Changes in v21 (store officer: shop orders):
--     * local_orders: courier, dispatched_at, cancel_reason (shown to the customer).
--     Existing database:  ALTER TABLE local_orders ADD COLUMN courier VARCHAR(60) NULL AFTER delivery_status,
--       ADD COLUMN dispatched_at DATETIME NULL AFTER courier, ADD COLUMN cancel_reason VARCHAR(255) NULL AFTER cancelled_at;
--   Changes in v20 (surplus shop checkout, simulated payment):
--     * local_orders: recipient_name, phone (who receives the parcel), payment_method_id (chosen at checkout),
--       cancelled_at.
--     * payments: account_hint (e.g. "017•••••678" or "•••• 4242"; never a full number), failure_reason, created_at.
--     Existing database (local_orders must be empty):
--       ALTER TABLE local_orders ADD COLUMN recipient_name VARCHAR(120) NOT NULL AFTER customer_id,
--         ADD COLUMN phone VARCHAR(30) NOT NULL AFTER recipient_name, ADD COLUMN payment_method_id INT NULL AFTER express_fee,
--         ADD COLUMN cancelled_at DATETIME NULL AFTER delivered_at,
--         ADD FOREIGN KEY (payment_method_id) REFERENCES payment_methods(method_id);
--       ALTER TABLE payments ADD COLUMN account_hint VARCHAR(40) NULL AFTER txn_ref,
--         ADD COLUMN failure_reason VARCHAR(255) NULL AFTER status, ADD COLUMN created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP;
--   Changes in v19 (buyer pays in the portal, simulated):
--     * export_payments: status (Pending = sent by the buyer, waiting for the merchandiser; Confirmed; Rejected),
--       source (Merchandiser or Buyer), bank_name, decided_by, decided_at, reject_reason.
--       Only Confirmed payments count towards the invoice.
--     Existing database:  ALTER TABLE export_payments
--       ADD COLUMN status ENUM('Pending','Confirmed','Rejected') NOT NULL DEFAULT 'Confirmed' AFTER note,
--       ADD COLUMN source ENUM('Merchandiser','Buyer') NOT NULL DEFAULT 'Merchandiser' AFTER status,
--       ADD COLUMN bank_name VARCHAR(120) NULL AFTER bank_ref,
--       ADD COLUMN decided_by BIGINT NULL, ADD COLUMN decided_at DATETIME NULL, ADD COLUMN reject_reason VARCHAR(255) NULL,
--       ADD FOREIGN KEY (decided_by) REFERENCES users(user_id);
--   Changes in v18 (export invoice and payment):
--     * invoices: an export invoice may be in BDT too (orders are priced in taka), due_date, created_by,
--       one invoice per shipment (UNIQUE shipment_id). Status: Issued -> Paid (or Void).
--     * export_payments (new): money received from a buyer for an export invoice (TT or LC, bank reference).
--       The shop's payments table (bKash/Nagad/Card/COD) stays for local orders.
--     Existing database:
--       ALTER TABLE invoices DROP CHECK invoices_chk_2;
--       ALTER TABLE invoices ADD COLUMN due_date DATE NULL AFTER status, ADD COLUMN created_by BIGINT NULL,
--         ADD UNIQUE (shipment_id), ADD CONSTRAINT invoices_market_chk CHECK (
--           (market = 'EXPORT' AND shipment_id IS NOT NULL AND local_order_id IS NULL) OR
--           (market = 'LOCAL' AND currency = 'BDT' AND local_order_id IS NOT NULL AND shipment_id IS NULL)),
--         ADD FOREIGN KEY (created_by) REFERENCES users(user_id);
--       then CREATE TABLE export_payments (below).
--   Changes in v17 (merchandiser: shipping):
--     * shipments: mode (Sea/Air/Road), tracking_no (BL/AWB), delivered_date, created_by, shipped_by,
--       created_at; one shipment per order (UNIQUE po_id).
--     * packing_lists: pcs_per_carton and kg_per_piece (the auto-pack settings).
--     Existing database (shipments must be empty):
--       ALTER TABLE shipments ADD COLUMN mode ENUM('Sea','Air','Road') NULL AFTER ship_date,
--         ADD COLUMN tracking_no VARCHAR(80) NULL AFTER carrier, ADD COLUMN delivered_date DATE NULL AFTER status,
--         ADD COLUMN created_by BIGINT NOT NULL, ADD COLUMN shipped_by BIGINT NULL,
--         ADD COLUMN created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP, ADD UNIQUE (po_id),
--         ADD FOREIGN KEY (created_by) REFERENCES users(user_id), ADD FOREIGN KEY (shipped_by) REFERENCES users(user_id);
--       ALTER TABLE packing_lists ADD COLUMN pcs_per_carton INT NOT NULL DEFAULT 1,
--         ADD COLUMN kg_per_piece DECIMAL(6,3) NOT NULL DEFAULT 0, ADD CHECK (pcs_per_carton > 0);
--   Changes in v16 (store officer: purchases):
--     * procurements: expected_date, note, created_by (who ordered), received_by, created_at.
--     Existing database:  ALTER TABLE procurements ADD COLUMN expected_date DATE NULL AFTER order_date,
--       ADD COLUMN note VARCHAR(255) NULL, ADD COLUMN created_by BIGINT NOT NULL,
--       ADD COLUMN received_by BIGINT NULL, ADD COLUMN created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
--       ADD FOREIGN KEY (created_by) REFERENCES users(user_id), ADD FOREIGN KEY (received_by) REFERENCES users(user_id);
--     (procurements must be empty for the NOT NULL created_by column.)
--   Changes in v15 (store officer: stock and suppliers):
--     * stock_transactions: note (why stock was moved by hand, e.g. "Opening stock", "Damaged").
--     * Starter suppliers and materials (made-up suppliers, taka prices).
--     Existing database:  ALTER TABLE stock_transactions ADD COLUMN note VARCHAR(255) NULL AFTER quantity;
--       then run the "Starter suppliers and materials" INSERTs below.
--   Changes in v14 (production manager portal):
--     * production_plans: one plan per style (an order has one style), so UNIQUE(style_id).
--     Existing database:  ALTER TABLE production_plans ADD UNIQUE (style_id);
--   Changes in v13 (QC inspector portal):
--     * batches: plan_id may be empty (the production planning module is not built yet; a QC
--       inspector makes a batch of finished pieces when inspecting). Batch numbers are unique per style.
--     Existing database:  ALTER TABLE batches MODIFY plan_id BIGINT NULL, ADD UNIQUE (style_id, batch_no);
--   Changes in v12 (buyers approve samples in their portal):
--     * samples: note (the merchandiser's note when making it), tracking_no (courier),
--       decided_by (who approved/rejected: the buyer, or a merchandiser recording an email reply).
--       remarks now holds only the comments that came with the decision.
--     Existing database:  ALTER TABLE samples ADD COLUMN note VARCHAR(255) NULL AFTER sample_type,
--       ADD COLUMN tracking_no VARCHAR(60) NULL AFTER submitted_on,
--       ADD COLUMN decided_by BIGINT NULL AFTER rejected_on,
--       ADD FOREIGN KEY (decided_by) REFERENCES users(user_id);
--     UPDATE samples SET note = remarks, remarks = NULL WHERE status IN ('Pending','Submitted');
--   Changes in v11 (merchandiser Samples page):
--     * samples: added remarks (the buyer's comments), rejected_on and created_at.
--     Existing database:  ALTER TABLE samples ADD COLUMN remarks VARCHAR(255) NULL AFTER status,
--       ADD COLUMN rejected_on DATE NULL AFTER approved_on,
--       ADD COLUMN created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP;
--   Changes in v10 (Design Studio): prices in taka (BDT); Pant added (waist sizes 28-40);
--     inquiry_designs: wanted_delivery replaces notes.
--   Changes in v9 (Design Studio: prints per position, sizes, price):
--     * inquiry_designs: est_unit_price + est_total (our price when sent); logo/text moved out.
--     * inquiry_prints: one row per print position, each with its own logo or text.
--     * inquiry_sizes: quantity per size; inquiries.quantity is their sum.
--   Changes in v8 (for the buyer Design Studio):
--     * inquiry_designs: the garment, fabric, colour and printing a buyer chose (one per inquiry).
--   Changes in v7 (for forgot password):
--     * password_reset_tokens: added attempts and sent_at (same limits as the sign-up code).
--   Changes in v6 (for email verification):
--     * pending_registrations: a sign-up form waits here with its 6-digit email code
--       (only the code's SHA-256 is stored). The users row is created only after the right code.
--   Design rule: the DATABASE enforces structure (keys, uniqueness, CHECKs, grade/destination).
--   The C++ SERVICE layer enforces workflow (status order, stock, production limits, etc.).
--   No triggers are used. See the notes at the bottom for what the services must do.
--   

-- MySQL dump 10.13  Distrib 26.10.0, for macos26.6 (arm64)
--
-- Host: localhost    Database: garmentoms_bd
-- ------------------------------------------------------
-- Server version	26.10.0

/*!40101 SET @OLD_CHARACTER_SET_CLIENT=@@CHARACTER_SET_CLIENT */;
/*!40101 SET @OLD_CHARACTER_SET_RESULTS=@@CHARACTER_SET_RESULTS */;
/*!40101 SET @OLD_COLLATION_CONNECTION=@@COLLATION_CONNECTION */;
/*!50503 SET NAMES utf8mb4 */;
/*!40103 SET @OLD_TIME_ZONE=@@TIME_ZONE */;
/*!40103 SET TIME_ZONE='+00:00' */;
/*!40014 SET @OLD_UNIQUE_CHECKS=@@UNIQUE_CHECKS, UNIQUE_CHECKS=0 */;
/*!40014 SET @OLD_FOREIGN_KEY_CHECKS=@@FOREIGN_KEY_CHECKS, FOREIGN_KEY_CHECKS=0 */;
/*!40101 SET @OLD_SQL_MODE=@@SQL_MODE, SQL_MODE='NO_AUTO_VALUE_ON_ZERO' */;
/*!40111 SET @OLD_SQL_NOTES=@@SQL_NOTES, SQL_NOTES=0 */;

--
-- Current Database: `garmentoms_bd`
--

CREATE DATABASE /*!32312 IF NOT EXISTS*/ `garmentoms_bd` /*!40100 DEFAULT CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci */ /*!80016 DEFAULT ENCRYPTION='N' */;

USE `garmentoms_bd`;

--
-- Table structure for table `admin_log`
--

DROP TABLE IF EXISTS `admin_log`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `admin_log` (
  `log_id` bigint NOT NULL AUTO_INCREMENT,
  `admin_id` bigint DEFAULT NULL,
  `admin_name` varchar(120) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `area` enum('Users','Settings') CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `action` varchar(60) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `details` varchar(255) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`log_id`),
  KEY `created_at` (`created_at`),
  KEY `admin_id` (`admin_id`),
  CONSTRAINT `admin_log_ibfk_1` FOREIGN KEY (`admin_id`) REFERENCES `users` (`user_id`) ON DELETE SET NULL
) ENGINE=InnoDB AUTO_INCREMENT=2 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `admin_log`
--

LOCK TABLES `admin_log` WRITE;
/*!40000 ALTER TABLE `admin_log` DISABLE KEYS */;
INSERT INTO `admin_log` VALUES (1,1,'System Admin','Users','Approved account','Ratul Hassan Niloy (stafftrail, QC Inspector)','2026-12-01 18:17:41');
/*!40000 ALTER TABLE `admin_log` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `batches`
--

DROP TABLE IF EXISTS `batches`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `batches` (
  `batch_id` bigint NOT NULL AUTO_INCREMENT,
  `plan_id` bigint DEFAULT NULL,
  `style_id` bigint NOT NULL,
  `batch_no` varchar(60) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `quantity` int NOT NULL,
  PRIMARY KEY (`batch_id`),
  UNIQUE KEY `style_id` (`style_id`,`batch_no`),
  UNIQUE KEY `plan_id` (`plan_id`,`batch_no`),
  CONSTRAINT `batches_ibfk_1` FOREIGN KEY (`plan_id`) REFERENCES `production_plans` (`plan_id`),
  CONSTRAINT `batches_ibfk_2` FOREIGN KEY (`style_id`) REFERENCES `po_styles` (`style_id`),
  CONSTRAINT `batches_chk_1` CHECK ((`quantity` > 0))
) ENGINE=InnoDB AUTO_INCREMENT=55 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `batches`
--

LOCK TABLES `batches` WRITE;
/*!40000 ALTER TABLE `batches` DISABLE KEYS */;
INSERT INTO `batches` VALUES (33,6,42,'B-01',300),(34,7,43,'B-01',212),(35,7,43,'B-02',212),(36,7,43,'B-03',3),(37,8,44,'B-01',155),(38,8,44,'B-02',155),(39,8,44,'B-03',5),(40,9,45,'B-01',125),(41,9,45,'B-02',125),(42,9,45,'B-03',5),(43,10,46,'B-01',140),(44,10,46,'B-02',140),(45,10,46,'B-03',5),(46,11,47,'B-01',80),(47,11,47,'B-02',80),(48,11,47,'B-03',5),(49,12,48,'B-01',125),(50,12,48,'B-02',125),(51,12,48,'B-03',5),(52,13,49,'B-01',63),(53,13,49,'B-02',63),(54,14,50,'B-01',50);
/*!40000 ALTER TABLE `batches` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `bom_items`
--

DROP TABLE IF EXISTS `bom_items`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `bom_items` (
  `bom_item_id` bigint NOT NULL AUTO_INCREMENT,
  `bom_id` bigint NOT NULL,
  `material_id` bigint NOT NULL,
  `qty_per_piece` decimal(14,4) NOT NULL,
  `wastage_pct` decimal(6,2) NOT NULL DEFAULT '0.00',
  PRIMARY KEY (`bom_item_id`),
  UNIQUE KEY `bom_id` (`bom_id`,`material_id`),
  KEY `material_id` (`material_id`),
  CONSTRAINT `bom_items_ibfk_1` FOREIGN KEY (`bom_id`) REFERENCES `boms` (`bom_id`) ON DELETE CASCADE,
  CONSTRAINT `bom_items_ibfk_2` FOREIGN KEY (`material_id`) REFERENCES `materials` (`material_id`),
  CONSTRAINT `bom_items_chk_1` CHECK ((`qty_per_piece` > 0)),
  CONSTRAINT `bom_items_chk_2` CHECK ((`wastage_pct` >= 0))
) ENGINE=InnoDB AUTO_INCREMENT=91 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `bom_items`
--

LOCK TABLES `bom_items` WRITE;
/*!40000 ALTER TABLE `bom_items` DISABLE KEYS */;
INSERT INTO `bom_items` VALUES (15,4,5,1.0000,0.00),(16,5,1,0.2000,5.00),(17,5,4,0.0200,5.00),(18,5,7,0.0400,3.00),(19,5,10,1.0000,2.00),(20,5,11,1.0000,2.00),(21,5,12,1.0000,2.00),(22,5,13,1.0000,2.00),(23,5,14,0.0250,0.00),(24,6,2,0.2800,5.00),(25,6,4,0.0300,5.00),(26,6,8,3.0000,3.00),(27,6,7,0.0400,3.00),(28,6,10,1.0000,2.00),(29,6,11,1.0000,2.00),(30,6,12,1.0000,2.00),(31,6,13,1.0000,2.00),(32,6,14,0.0250,0.00),(33,7,6,1.6000,6.00),(34,7,8,10.0000,3.00),(35,7,7,0.0600,3.00),(36,7,10,1.0000,2.00),(37,7,11,1.0000,2.00),(38,7,12,1.0000,2.00),(39,7,13,1.0000,2.00),(40,7,14,0.0250,0.00),(41,8,3,0.5500,6.00),(42,8,4,0.0500,5.00),(43,8,7,0.0400,3.00),(44,8,10,1.0000,2.00),(45,8,11,1.0000,2.00),(46,8,12,1.0000,2.00),(47,8,13,1.0000,2.00),(48,8,14,0.0500,0.00),(49,9,5,1.8000,6.00),(50,9,9,1.0000,2.00),(51,9,7,0.0600,3.00),(52,9,10,1.0000,2.00),(53,9,11,1.0000,2.00),(54,9,12,1.0000,2.00),(55,9,13,1.0000,2.00),(56,9,14,0.0500,0.00),(57,10,5,1.3000,6.00),(58,10,8,1.0000,3.00),(59,10,9,1.0000,2.00),(60,10,7,0.0600,3.00),(61,10,10,1.0000,2.00),(62,10,11,1.0000,2.00),(63,10,12,1.0000,2.00),(64,10,13,1.0000,2.00),(65,10,14,0.0250,0.00),(66,11,3,0.4500,6.00),(67,11,4,0.0500,5.00),(68,11,7,0.0400,3.00),(69,11,10,1.0000,2.00),(70,11,11,1.0000,2.00),(71,11,12,1.0000,2.00),(72,11,13,1.0000,2.00),(73,11,14,0.0500,0.00),(74,12,1,0.2000,5.00),(75,12,4,0.0200,5.00),(76,12,7,0.0400,3.00),(77,12,10,1.0000,2.00),(78,12,11,1.0000,2.00),(79,12,12,1.0000,2.00),(80,12,13,1.0000,2.00),(81,12,14,0.0250,0.00),(82,13,5,0.8000,6.00),(83,13,8,1.0000,3.00),(84,13,9,1.0000,2.00),(85,13,7,0.0600,3.00),(86,13,10,1.0000,2.00),(87,13,11,1.0000,2.00),(88,13,12,1.0000,2.00),(89,13,13,1.0000,2.00),(90,13,14,0.0250,0.00);
/*!40000 ALTER TABLE `bom_items` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `boms`
--

DROP TABLE IF EXISTS `boms`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `boms` (
  `bom_id` bigint NOT NULL AUTO_INCREMENT,
  `style_id` bigint NOT NULL,
  `version` int NOT NULL DEFAULT '1',
  `created_on` date NOT NULL,
  PRIMARY KEY (`bom_id`),
  UNIQUE KEY `style_id` (`style_id`,`version`),
  CONSTRAINT `boms_ibfk_1` FOREIGN KEY (`style_id`) REFERENCES `po_styles` (`style_id`) ON DELETE CASCADE
) ENGINE=InnoDB AUTO_INCREMENT=14 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `boms`
--

LOCK TABLES `boms` WRITE;
/*!40000 ALTER TABLE `boms` DISABLE KEYS */;
INSERT INTO `boms` VALUES (4,42,1,'2026-11-28'),(5,43,1,'2026-12-02'),(6,44,1,'2026-12-02'),(7,45,1,'2026-12-02'),(8,46,1,'2026-12-02'),(9,47,1,'2026-12-02'),(10,48,1,'2026-12-02'),(11,49,1,'2026-12-02'),(12,50,1,'2026-12-02'),(13,51,1,'2026-12-02');
/*!40000 ALTER TABLE `boms` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `buyers`
--

DROP TABLE IF EXISTS `buyers`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `buyers` (
  `buyer_id` bigint NOT NULL AUTO_INCREMENT,
  `user_id` bigint DEFAULT NULL,
  `name` varchar(160) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `country` varchar(80) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `email` varchar(160) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `phone` varchar(30) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `address` text CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci,
  PRIMARY KEY (`buyer_id`),
  UNIQUE KEY `user_id` (`user_id`),
  CONSTRAINT `buyers_ibfk_1` FOREIGN KEY (`user_id`) REFERENCES `users` (`user_id`)
) ENGINE=InnoDB AUTO_INCREMENT=50 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `buyers`
--

LOCK TABLES `buyers` WRITE;
/*!40000 ALTER TABLE `buyers` DISABLE KEYS */;
INSERT INTO `buyers` VALUES (39,86,'Buyer Niloy','Bangladesh','user1@example.com','01700000000','House 1, Road 1, Dhaka, Bangladesh');
/*!40000 ALTER TABLE `buyers` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `cart_items`
--

DROP TABLE IF EXISTS `cart_items`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `cart_items` (
  `cart_item_id` bigint NOT NULL AUTO_INCREMENT,
  `cart_id` bigint NOT NULL,
  `item_id` bigint NOT NULL,
  `added_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`cart_item_id`),
  UNIQUE KEY `cart_id` (`cart_id`,`item_id`),
  KEY `item_id` (`item_id`),
  CONSTRAINT `cart_items_ibfk_1` FOREIGN KEY (`cart_id`) REFERENCES `carts` (`cart_id`) ON DELETE CASCADE,
  CONSTRAINT `cart_items_ibfk_2` FOREIGN KEY (`item_id`) REFERENCES `graded_items` (`item_id`) ON DELETE CASCADE
) ENGINE=InnoDB AUTO_INCREMENT=37 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `cart_items`
--

LOCK TABLES `cart_items` WRITE;
/*!40000 ALTER TABLE `cart_items` DISABLE KEYS */;
/*!40000 ALTER TABLE `cart_items` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `carton_items`
--

DROP TABLE IF EXISTS `carton_items`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `carton_items` (
  `carton_item_id` bigint NOT NULL AUTO_INCREMENT,
  `carton_id` bigint NOT NULL,
  `po_item_id` bigint NOT NULL,
  `quantity` int NOT NULL,
  PRIMARY KEY (`carton_item_id`),
  UNIQUE KEY `carton_id` (`carton_id`,`po_item_id`),
  KEY `po_item_id` (`po_item_id`),
  CONSTRAINT `carton_items_ibfk_1` FOREIGN KEY (`carton_id`) REFERENCES `cartons` (`carton_id`) ON DELETE CASCADE,
  CONSTRAINT `carton_items_ibfk_2` FOREIGN KEY (`po_item_id`) REFERENCES `po_items` (`po_item_id`),
  CONSTRAINT `carton_items_chk_1` CHECK ((`quantity` > 0))
) ENGINE=InnoDB AUTO_INCREMENT=88 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `carton_items`
--

LOCK TABLES `carton_items` WRITE;
/*!40000 ALTER TABLE `carton_items` DISABLE KEYS */;
INSERT INTO `carton_items` VALUES (9,9,83,24),(10,10,83,24),(11,11,83,24),(12,12,83,24),(13,13,83,2),(14,14,84,24),(15,15,84,24),(16,16,84,24),(17,17,84,24),(18,18,84,1),(19,19,85,24),(20,20,85,24),(21,21,85,24),(22,22,85,24),(23,23,85,4),(24,24,86,24),(25,25,86,24),(26,26,86,12),(27,27,87,24),(28,28,87,24),(29,29,87,24),(30,30,87,24),(31,31,87,24),(32,32,88,24),(33,33,88,24),(34,34,88,24),(35,35,88,24),(36,36,88,24),(37,37,89,24),(38,38,89,24),(39,39,89,21),(40,40,90,24),(41,41,90,3),(42,42,91,24),(43,43,91,15),(44,44,92,24),(45,45,92,24),(46,46,92,24),(47,47,92,18),(48,48,93,24),(49,49,93,24),(50,50,93,24),(51,51,93,17),(52,52,94,24),(53,53,94,24),(54,54,94,1),(55,55,95,18),(56,56,96,24),(57,57,96,6),(58,58,97,24),(59,59,97,24),(60,60,97,21),(61,61,98,24),(62,62,98,24),(63,63,98,22),(64,64,99,24),(65,65,99,16),(66,66,100,19),(67,67,101,24),(68,68,101,16),(69,69,102,24),(70,70,102,24),(71,71,102,24),(72,72,102,8),(73,73,103,24),(74,74,103,24),(75,75,103,24),(76,76,103,8),(77,77,104,24),(78,78,104,16),(79,79,105,20),(80,80,106,20),(81,81,107,24),(82,82,107,16),(83,83,108,24),(84,84,108,16),(85,85,109,24),(86,86,109,6),(87,87,110,10);
/*!40000 ALTER TABLE `carton_items` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `cartons`
--

DROP TABLE IF EXISTS `cartons`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `cartons` (
  `carton_id` bigint NOT NULL AUTO_INCREMENT,
  `packing_list_id` bigint NOT NULL,
  `carton_no` varchar(40) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `gross_weight` decimal(8,2) DEFAULT NULL,
  PRIMARY KEY (`carton_id`),
  UNIQUE KEY `packing_list_id` (`packing_list_id`,`carton_no`),
  CONSTRAINT `cartons_ibfk_1` FOREIGN KEY (`packing_list_id`) REFERENCES `packing_lists` (`packing_list_id`) ON DELETE CASCADE,
  CONSTRAINT `cartons_chk_1` CHECK (((`gross_weight` is null) or (`gross_weight` > 0)))
) ENGINE=InnoDB AUTO_INCREMENT=88 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `cartons`
--

LOCK TABLES `cartons` WRITE;
/*!40000 ALTER TABLE `cartons` DISABLE KEYS */;
INSERT INTO `cartons` VALUES (9,3,'C-001',6.80),(10,3,'C-002',6.80),(11,3,'C-003',6.80),(12,3,'C-004',6.80),(13,3,'C-005',1.30),(14,3,'C-006',6.80),(15,3,'C-007',6.80),(16,3,'C-008',6.80),(17,3,'C-009',6.80),(18,3,'C-010',1.05),(19,3,'C-011',6.80),(20,3,'C-012',6.80),(21,3,'C-013',6.80),(22,3,'C-014',6.80),(23,3,'C-015',1.80),(24,4,'C-001',8.00),(25,4,'C-002',8.00),(26,4,'C-003',4.40),(27,4,'C-004',8.00),(28,4,'C-005',8.00),(29,4,'C-006',8.00),(30,4,'C-007',8.00),(31,4,'C-008',8.00),(32,4,'C-009',8.00),(33,4,'C-010',8.00),(34,4,'C-011',8.00),(35,4,'C-012',8.00),(36,4,'C-013',8.00),(37,4,'C-014',8.00),(38,4,'C-015',8.00),(39,4,'C-016',7.10),(40,4,'C-017',8.00),(41,4,'C-018',1.70),(42,5,'C-001',8.00),(43,5,'C-002',5.30),(44,5,'C-003',8.00),(45,5,'C-004',8.00),(46,5,'C-005',8.00),(47,5,'C-006',6.20),(48,5,'C-007',8.00),(49,5,'C-008',8.00),(50,5,'C-009',8.00),(51,5,'C-010',5.90),(52,5,'C-011',8.00),(53,5,'C-012',8.00),(54,5,'C-013',1.10),(55,5,'C-014',6.20),(56,6,'C-001',8.00),(57,6,'C-002',2.60),(58,6,'C-003',8.00),(59,6,'C-004',8.00),(60,6,'C-005',7.10),(61,6,'C-006',8.00),(62,6,'C-007',8.00),(63,6,'C-008',7.40),(64,6,'C-009',8.00),(65,6,'C-010',5.60),(66,6,'C-011',6.50),(67,7,'C-001',17.60),(68,7,'C-002',12.00),(69,7,'C-003',17.60),(70,7,'C-004',17.60),(71,7,'C-005',17.60),(72,7,'C-006',6.40),(73,7,'C-007',17.60),(74,7,'C-008',17.60),(75,7,'C-009',17.60),(76,7,'C-010',6.40),(77,7,'C-011',17.60),(78,7,'C-012',12.00),(79,7,'C-013',14.80),(80,8,'C-001',18.80),(81,8,'C-002',22.40),(82,8,'C-003',15.20),(83,8,'C-004',22.40),(84,8,'C-005',15.20),(85,8,'C-006',22.40),(86,8,'C-007',6.20),(87,8,'C-008',9.80);
/*!40000 ALTER TABLE `cartons` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `carts`
--

DROP TABLE IF EXISTS `carts`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `carts` (
  `cart_id` bigint NOT NULL AUTO_INCREMENT,
  `customer_id` bigint NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`cart_id`),
  UNIQUE KEY `customer_id` (`customer_id`),
  CONSTRAINT `carts_ibfk_1` FOREIGN KEY (`customer_id`) REFERENCES `customers` (`customer_id`) ON DELETE CASCADE
) ENGINE=InnoDB AUTO_INCREMENT=3 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `carts`
--

LOCK TABLES `carts` WRITE;
/*!40000 ALTER TABLE `carts` DISABLE KEYS */;
INSERT INTO `carts` VALUES (2,28,'2026-11-27 16:31:54');
/*!40000 ALTER TABLE `carts` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `cost_sheets`
--

DROP TABLE IF EXISTS `cost_sheets`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `cost_sheets` (
  `cost_id` bigint NOT NULL AUTO_INCREMENT,
  `inquiry_id` bigint NOT NULL,
  `fabric_cost` decimal(12,2) NOT NULL DEFAULT '0.00',
  `trims_cost` decimal(12,2) NOT NULL DEFAULT '0.00',
  `cm_cost` decimal(12,2) NOT NULL DEFAULT '0.00',
  `overhead` decimal(12,2) NOT NULL DEFAULT '0.00',
  `margin_pct` decimal(6,2) NOT NULL DEFAULT '0.00',
  `quoted_price` decimal(13,2) GENERATED ALWAYS AS (round(((((`fabric_cost` + `trims_cost`) + `cm_cost`) + `overhead`) * (1 + (`margin_pct` / 100))),2)) STORED,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`cost_id`),
  KEY `inquiry_id` (`inquiry_id`),
  CONSTRAINT `cost_sheets_ibfk_1` FOREIGN KEY (`inquiry_id`) REFERENCES `inquiries` (`inquiry_id`),
  CONSTRAINT `cost_sheets_chk_1` CHECK (((`fabric_cost` >= 0) and (`trims_cost` >= 0) and (`cm_cost` >= 0) and (`overhead` >= 0))),
  CONSTRAINT `cost_sheets_chk_2` CHECK ((`margin_pct` >= 0))
) ENGINE=InnoDB AUTO_INCREMENT=41 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `cost_sheets`
--

LOCK TABLES `cost_sheets` WRITE;
/*!40000 ALTER TABLE `cost_sheets` DISABLE KEYS */;
INSERT INTO `cost_sheets` (`cost_id`, `inquiry_id`, `fabric_cost`, `trims_cost`, `cm_cost`, `overhead`, `margin_pct`, `created_at`) VALUES (23,68,203.00,0.00,127.00,0.00,15.00,'2026-11-27 17:39:25'),(24,69,397.10,0.00,258.40,0.00,15.00,'2026-12-01 18:58:02'),(25,70,126.41,30.51,47.95,13.08,14.00,'2026-09-28 03:24:00'),(26,71,216.08,52.16,81.96,22.35,15.00,'2026-10-06 07:46:00'),(27,72,242.70,58.58,92.06,25.11,12.00,'2026-10-10 07:45:00'),(28,73,460.04,111.04,174.50,47.59,12.00,'2026-10-20 09:54:00'),(29,74,564.75,136.32,214.21,58.42,14.00,'2026-11-01 11:41:00'),(30,75,294.03,70.97,111.53,30.42,16.00,'2026-11-06 03:24:00'),(31,76,373.04,90.04,141.50,38.59,15.00,'2026-11-12 07:23:00'),(32,77,127.91,30.88,48.52,13.23,12.00,'2026-11-16 03:14:00'),(33,78,193.73,46.76,73.48,20.04,14.00,'2026-11-20 06:34:00'),(34,79,207.12,49.99,78.56,21.43,16.00,'2026-11-23 05:32:00'),(35,80,132.88,32.07,50.40,13.75,18.00,'2026-11-26 04:37:00'),(36,81,481.57,116.24,182.67,49.82,14.00,'2026-11-28 04:42:00'),(37,82,254.70,61.48,96.61,26.35,15.00,'2026-11-29 08:00:00'),(38,83,194.35,46.91,73.72,20.11,18.00,'2026-11-10 11:55:00'),(39,87,201.07,48.53,76.27,20.80,14.00,'2026-12-01 19:39:28'),(40,88,117.65,28.40,44.62,12.17,22.00,'2026-11-24 07:40:00');
/*!40000 ALTER TABLE `cost_sheets` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `customers`
--

DROP TABLE IF EXISTS `customers`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `customers` (
  `customer_id` bigint NOT NULL AUTO_INCREMENT,
  `user_id` bigint NOT NULL,
  `name` varchar(120) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `phone` varchar(30) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `district` varchar(60) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `address` text CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci,
  PRIMARY KEY (`customer_id`),
  UNIQUE KEY `user_id` (`user_id`),
  CONSTRAINT `customers_ibfk_1` FOREIGN KEY (`user_id`) REFERENCES `users` (`user_id`)
) ENGINE=InnoDB AUTO_INCREMENT=32 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `customers`
--

LOCK TABLES `customers` WRITE;
/*!40000 ALTER TABLE `customers` DISABLE KEYS */;
INSERT INTO `customers` VALUES (28,107,'Customer Imty','01700000000','Dhaka','House 1, Road 1, Dhaka, Bangladesh');
/*!40000 ALTER TABLE `customers` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `defect_types`
--

DROP TABLE IF EXISTS `defect_types`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `defect_types` (
  `defect_type_id` bigint NOT NULL AUTO_INCREMENT,
  `name` varchar(120) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `severity` enum('Minor','Major','Critical') CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `suggested_grade` varchar(2) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `is_active` tinyint(1) NOT NULL DEFAULT '1',
  PRIMARY KEY (`defect_type_id`),
  UNIQUE KEY `name` (`name`),
  KEY `suggested_grade` (`suggested_grade`),
  CONSTRAINT `defect_types_ibfk_1` FOREIGN KEY (`suggested_grade`) REFERENCES `grades` (`grade_code`)
) ENGINE=InnoDB AUTO_INCREMENT=9 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `defect_types`
--

LOCK TABLES `defect_types` WRITE;
/*!40000 ALTER TABLE `defect_types` DISABLE KEYS */;
INSERT INTO `defect_types` VALUES (1,'Loose thread','Minor','A2',1),(2,'Skipped stitch','Minor','A2',1),(3,'Puckering','Minor','A2',1),(4,'Small stain','Minor','B',1),(5,'Open seam','Major','B',1),(6,'Wrong measurement','Major','B',1),(7,'Shade variation','Major','B',1),(8,'Hole / cut','Critical','C',1);
/*!40000 ALTER TABLE `defect_types` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `export_payments`
--

DROP TABLE IF EXISTS `export_payments`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `export_payments` (
  `export_payment_id` bigint NOT NULL AUTO_INCREMENT,
  `invoice_id` bigint NOT NULL,
  `amount` decimal(14,2) NOT NULL,
  `method` enum('TT','LC') CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `bank_ref` varchar(100) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `bank_name` varchar(120) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `from_account` varchar(40) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `received_on` date NOT NULL,
  `note` varchar(255) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `status` enum('Pending','Confirmed','Rejected') CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL DEFAULT 'Confirmed',
  `source` enum('Merchandiser','Buyer') CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL DEFAULT 'Merchandiser',
  `recorded_by` bigint NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  `decided_by` bigint DEFAULT NULL,
  `decided_at` datetime DEFAULT NULL,
  `reject_reason` varchar(255) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  PRIMARY KEY (`export_payment_id`),
  KEY `invoice_id` (`invoice_id`),
  KEY `recorded_by` (`recorded_by`),
  KEY `decided_by` (`decided_by`),
  CONSTRAINT `export_payments_ibfk_1` FOREIGN KEY (`invoice_id`) REFERENCES `invoices` (`invoice_id`),
  CONSTRAINT `export_payments_ibfk_2` FOREIGN KEY (`recorded_by`) REFERENCES `users` (`user_id`),
  CONSTRAINT `export_payments_ibfk_3` FOREIGN KEY (`decided_by`) REFERENCES `users` (`user_id`),
  CONSTRAINT `export_payments_chk_1` CHECK ((`amount` > 0))
) ENGINE=InnoDB AUTO_INCREMENT=8 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `export_payments`
--

LOCK TABLES `export_payments` WRITE;
/*!40000 ALTER TABLE `export_payments` DISABLE KEYS */;
INSERT INTO `export_payments` VALUES (1,1,111952.50,'TT','TT-20261128-939165','City Bank',NULL,'2026-11-28','Sent from the buyer portal (simulated)','Confirmed','Buyer',86,'2026-11-27 18:23:21',87,'2026-11-28 00:26:22',NULL),(2,3,49195.08,'TT','TT-20261202-074192','Dutch-Bangla Bank','•••• 9021','2026-10-22','Sent from the buyer portal (simulated)','Confirmed','Buyer',86,'2026-10-22 11:52:00',87,'2026-10-23 11:15:00',NULL),(3,3,49195.08,'TT','TT-20261202-815985','Dutch-Bangla Bank','•••• 9021','2026-10-30','Sent from the buyer portal (simulated)','Confirmed','Buyer',86,'2026-10-30 07:10:00',87,'2026-10-31 10:40:00',NULL),(4,4,61051.28,'TT','TT-20261202-378882','Dutch-Bangla Bank','•••• 9021','2026-10-30','Sent from the buyer portal (simulated)','Confirmed','Buyer',86,'2026-10-30 10:24:00',87,'2026-10-31 15:52:00',NULL),(5,4,61051.27,'TT','TT-20261202-108676','Dutch-Bangla Bank','•••• 9021','2026-11-07','Sent from the buyer portal (simulated)','Confirmed','Buyer',86,'2026-11-07 09:31:00',87,'2026-11-08 11:12:00',NULL),(6,6,115485.50,'TT','TT-20261202-561984','Dutch-Bangla Bank','•••• 9021','2026-11-13','Sent from the buyer portal (simulated)','Confirmed','Buyer',86,'2026-11-13 10:42:00',87,'2026-11-14 14:00:00',NULL),(7,6,115485.50,'TT','TT-20261202-138136','Dutch-Bangla Bank','•••• 9021','2026-12-01','Sent from the buyer portal (simulated)','Pending','Buyer',86,'2026-12-01 09:55:00',NULL,NULL,NULL);
/*!40000 ALTER TABLE `export_payments` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `exchange_rates`
--

DROP TABLE IF EXISTS `exchange_rates`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `exchange_rates` (
  `id` int NOT NULL,
  `usd_to_bdt` decimal(10,2) NOT NULL,
  PRIMARY KEY (`id`),
  CONSTRAINT `exchange_rates_chk_1` CHECK ((`usd_to_bdt` > 0))
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `exchange_rates`
--

LOCK TABLES `exchange_rates` WRITE;
/*!40000 ALTER TABLE `exchange_rates` DISABLE KEYS */;
INSERT INTO `exchange_rates` VALUES (1,122.00);
/*!40000 ALTER TABLE `exchange_rates` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `graded_items`
--

DROP TABLE IF EXISTS `graded_items`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `graded_items` (
  `item_id` bigint NOT NULL AUTO_INCREMENT,
  `inspection_id` bigint NOT NULL,
  `po_item_id` bigint NOT NULL,
  `grade_code` varchar(2) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `destination` enum('EXPORT','SURPLUS') CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `base_price` decimal(12,2) NOT NULL,
  `final_price` decimal(12,2) NOT NULL,
  `status` enum('AVAILABLE','RESERVED','SOLD','SHIPPED') CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL DEFAULT 'AVAILABLE',
  `updated_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
  PRIMARY KEY (`item_id`),
  KEY `po_item_id` (`po_item_id`),
  KEY `grade_code` (`grade_code`,`destination`),
  KEY `idx_items_dest_status` (`destination`,`status`),
  KEY `idx_items_inspection` (`inspection_id`),
  CONSTRAINT `graded_items_ibfk_1` FOREIGN KEY (`inspection_id`) REFERENCES `inspections` (`inspection_id`),
  CONSTRAINT `graded_items_ibfk_2` FOREIGN KEY (`po_item_id`) REFERENCES `po_items` (`po_item_id`),
  CONSTRAINT `graded_items_ibfk_3` FOREIGN KEY (`grade_code`, `destination`) REFERENCES `grades` (`grade_code`, `destination`),
  CONSTRAINT `graded_items_chk_1` CHECK ((`base_price` >= 0)),
  CONSTRAINT `graded_items_chk_2` CHECK (((`final_price` >= 0) and (`final_price` <= `base_price`)))
) ENGINE=InnoDB AUTO_INCREMENT=5144 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `graded_items`
--

LOCK TABLES `graded_items` WRITE;
/*!40000 ALTER TABLE `graded_items` DISABLE KEYS */;
INSERT INTO `graded_items` VALUES (2966,33,83,'A2','SURPLUS',379.50,303.60,'SOLD','2026-11-27 18:35:16'),(2967,33,83,'A2','SURPLUS',379.50,303.60,'SOLD','2026-11-27 18:35:16'),(2968,33,84,'C','SURPLUS',379.50,151.80,'SOLD','2026-12-01 19:44:30'),(2969,33,84,'C','SURPLUS',379.50,151.80,'SOLD','2026-12-01 19:44:30'),(2970,33,84,'C','SURPLUS',379.50,151.80,'SOLD','2026-12-01 19:44:32'),(2971,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(2972,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(2973,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(2974,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(2975,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(2976,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(2977,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(2978,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(2979,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(2980,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(2981,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(2982,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(2983,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(2984,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(2985,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(2986,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(2987,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(2988,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(2989,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(2990,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(2991,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(2992,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(2993,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(2994,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(2995,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(2996,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(2997,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(2998,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(2999,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3000,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3001,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3002,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3003,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3004,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3005,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3006,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3007,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3008,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3009,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3010,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3011,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3012,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3013,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3014,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3015,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3016,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3017,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3018,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3019,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3020,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3021,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3022,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3023,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3024,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3025,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3026,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3027,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3028,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3029,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3030,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3031,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3032,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3033,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3034,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3035,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3036,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3037,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3038,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3039,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3040,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3041,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3042,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3043,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3044,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3045,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3046,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3047,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3048,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3049,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3050,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3051,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3052,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3053,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3054,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3055,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3056,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3057,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3058,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3059,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3060,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3061,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3062,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3063,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3064,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3065,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3066,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3067,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3068,33,83,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3069,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3070,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3071,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3072,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3073,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3074,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3075,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3076,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3077,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3078,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3079,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3080,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3081,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3082,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3083,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3084,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3085,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3086,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3087,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3088,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3089,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3090,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3091,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3092,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3093,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3094,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3095,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3096,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3097,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3098,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3099,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3100,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3101,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3102,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3103,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3104,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3105,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3106,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3107,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3108,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3109,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3110,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3111,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3112,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3113,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3114,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3115,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3116,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3117,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3118,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3119,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3120,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3121,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3122,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3123,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3124,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3125,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3126,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3127,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3128,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3129,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3130,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3131,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3132,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3133,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3134,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3135,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3136,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3137,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3138,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3139,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3140,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3141,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3142,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3143,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3144,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3145,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3146,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3147,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3148,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3149,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3150,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3151,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3152,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3153,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3154,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3155,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3156,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3157,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3158,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3159,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3160,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3161,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3162,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3163,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3164,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3165,33,84,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3166,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3167,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3168,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3169,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3170,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3171,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3172,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3173,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3174,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3175,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3176,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3177,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3178,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3179,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3180,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3181,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3182,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3183,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3184,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3185,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3186,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3187,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3188,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3189,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3190,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3191,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3192,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3193,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3194,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3195,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3196,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3197,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3198,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3199,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3200,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3201,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3202,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3203,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3204,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3205,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3206,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3207,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3208,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3209,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3210,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3211,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3212,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3213,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3214,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3215,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3216,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3217,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3218,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3219,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3220,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3221,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3222,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3223,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3224,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3225,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3226,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3227,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3228,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3229,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3230,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3231,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3232,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3233,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3234,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3235,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3236,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3237,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3238,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3239,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3240,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3241,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3242,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3243,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3244,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3245,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3246,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3247,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3248,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3249,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3250,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3251,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3252,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3253,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3254,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3255,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3256,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3257,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3258,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3259,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3260,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3261,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3262,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3263,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3264,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3265,33,85,'A1','EXPORT',379.50,379.50,'SHIPPED','2026-11-27 18:20:21'),(3266,34,86,'A2','SURPLUS',248.46,198.77,'AVAILABLE','2026-12-01 19:43:48'),(3267,34,87,'B','SURPLUS',248.46,149.08,'AVAILABLE','2026-12-01 19:43:48'),(3268,34,87,'B','SURPLUS',248.46,149.08,'AVAILABLE','2026-12-01 19:43:48'),(3269,34,88,'B','SURPLUS',248.46,149.08,'AVAILABLE','2026-12-01 19:43:48'),(3270,34,88,'B','SURPLUS',248.46,149.08,'AVAILABLE','2026-12-01 19:43:48'),(3271,34,88,'B','SURPLUS',248.46,149.08,'AVAILABLE','2026-12-01 19:43:48'),(3272,34,88,'A2','SURPLUS',248.46,198.77,'SOLD','2026-12-01 19:44:36'),(3273,34,88,'A2','SURPLUS',248.46,198.77,'SOLD','2026-12-01 19:44:36'),(3274,34,89,'B','SURPLUS',248.46,149.08,'AVAILABLE','2026-12-01 19:43:48'),(3275,34,89,'B','SURPLUS',248.46,149.08,'AVAILABLE','2026-12-01 19:43:48'),(3276,34,89,'B','SURPLUS',248.46,149.08,'AVAILABLE','2026-12-01 19:43:48'),(3277,34,90,'B','SURPLUS',248.46,149.08,'AVAILABLE','2026-12-01 19:43:48'),(3278,34,90,'B','SURPLUS',248.46,149.08,'AVAILABLE','2026-12-01 19:43:48'),(3279,34,90,'B','SURPLUS',248.46,149.08,'AVAILABLE','2026-12-01 19:43:48'),(3280,34,90,'A2','SURPLUS',248.46,198.77,'SOLD','2026-12-01 19:44:36'),(3281,34,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3282,34,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3283,34,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3284,34,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3285,34,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3286,34,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3287,34,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3288,34,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3289,34,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3290,34,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3291,34,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3292,34,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3293,34,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3294,34,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3295,34,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3296,34,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3297,34,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3298,34,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3299,34,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3300,34,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3301,34,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3302,34,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3303,34,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3304,34,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3305,34,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3306,34,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3307,34,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3308,34,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3309,34,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3310,34,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3311,34,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3312,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3313,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3314,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3315,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3316,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3317,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3318,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3319,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3320,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3321,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3322,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3323,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3324,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3325,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3326,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3327,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3328,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3329,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3330,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3331,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3332,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3333,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3334,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3335,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3336,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3337,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3338,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3339,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3340,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3341,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3342,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3343,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3344,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3345,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3346,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3347,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3348,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3349,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3350,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3351,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3352,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3353,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3354,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3355,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3356,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3357,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3358,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3359,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3360,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3361,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3362,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3363,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3364,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3365,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3366,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3367,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3368,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3369,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3370,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3371,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3372,34,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3373,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3374,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3375,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3376,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3377,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3378,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3379,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3380,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3381,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3382,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3383,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3384,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3385,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3386,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3387,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3388,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3389,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3390,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3391,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3392,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3393,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3394,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3395,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3396,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3397,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3398,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3399,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3400,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3401,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3402,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3403,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3404,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3405,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3406,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3407,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3408,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3409,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3410,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3411,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3412,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3413,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3414,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3415,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3416,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3417,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3418,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3419,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3420,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3421,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3422,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3423,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3424,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3425,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3426,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3427,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3428,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3429,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3430,34,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3431,34,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3432,34,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3433,34,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3434,34,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3435,34,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3436,34,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3437,34,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3438,34,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3439,34,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3440,34,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3441,34,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3442,34,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3443,34,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3444,34,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3445,34,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3446,34,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3447,34,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3448,34,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3449,34,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3450,34,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3451,34,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3452,34,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3453,34,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3454,34,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3455,34,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3456,34,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3457,34,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3458,34,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3459,34,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3460,34,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3461,34,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3462,34,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3463,34,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3464,34,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3465,34,90,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3466,34,90,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3467,34,90,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3468,34,90,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3469,34,90,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3470,34,90,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3471,34,90,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3472,34,90,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3473,34,90,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3474,34,90,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3475,34,90,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3476,34,90,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3477,34,90,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3478,35,86,'B','SURPLUS',248.46,149.08,'AVAILABLE','2026-12-01 19:43:48'),(3479,35,86,'B','SURPLUS',248.46,149.08,'AVAILABLE','2026-12-01 19:43:48'),(3480,35,86,'B','SURPLUS',248.46,149.08,'AVAILABLE','2026-12-01 19:43:48'),(3481,35,86,'B','SURPLUS',248.46,149.08,'AVAILABLE','2026-12-01 19:43:48'),(3482,35,87,'C','SURPLUS',248.46,99.38,'AVAILABLE','2026-12-01 19:43:48'),(3483,35,87,'B','SURPLUS',248.46,149.08,'AVAILABLE','2026-12-01 19:43:48'),(3484,35,87,'B','SURPLUS',248.46,149.08,'AVAILABLE','2026-12-01 19:43:48'),(3485,35,87,'B','SURPLUS',248.46,149.08,'AVAILABLE','2026-12-01 19:43:48'),(3486,35,89,'A2','SURPLUS',248.46,198.77,'AVAILABLE','2026-12-01 19:43:48'),(3487,35,89,'A2','SURPLUS',248.46,198.77,'AVAILABLE','2026-12-01 19:43:48'),(3488,35,89,'A2','SURPLUS',248.46,198.77,'AVAILABLE','2026-12-01 19:43:48'),(3489,35,90,'A2','SURPLUS',248.46,198.77,'SOLD','2026-12-01 19:44:36'),(3490,35,90,'A2','SURPLUS',248.46,198.77,'AVAILABLE','2026-12-01 19:43:48'),(3491,35,90,'A2','SURPLUS',248.46,198.77,'AVAILABLE','2026-12-01 19:43:48'),(3492,35,90,'B','SURPLUS',248.46,149.08,'AVAILABLE','2026-12-01 19:43:48'),(3493,35,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3494,35,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3495,35,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3496,35,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3497,35,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3498,35,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3499,35,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3500,35,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3501,35,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3502,35,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3503,35,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3504,35,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3505,35,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3506,35,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3507,35,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3508,35,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3509,35,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3510,35,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3511,35,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3512,35,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3513,35,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3514,35,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3515,35,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3516,35,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3517,35,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3518,35,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3519,35,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3520,35,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3521,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3522,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3523,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3524,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3525,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3526,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3527,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3528,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3529,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3530,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3531,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3532,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3533,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3534,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3535,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3536,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3537,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3538,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3539,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3540,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3541,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3542,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3543,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3544,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3545,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3546,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3547,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3548,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3549,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3550,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3551,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3552,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3553,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3554,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3555,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3556,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3557,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3558,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3559,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3560,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3561,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3562,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3563,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3564,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3565,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3566,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3567,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3568,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3569,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3570,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3571,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3572,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3573,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3574,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3575,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3576,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3577,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3578,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3579,35,87,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3580,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3581,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3582,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3583,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3584,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3585,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3586,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3587,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3588,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3589,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3590,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3591,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3592,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3593,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3594,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3595,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3596,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3597,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3598,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3599,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3600,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3601,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3602,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3603,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3604,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3605,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3606,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3607,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3608,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3609,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3610,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3611,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3612,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3613,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3614,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3615,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3616,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3617,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3618,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3619,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3620,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3621,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3622,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3623,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3624,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3625,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3626,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3627,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3628,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3629,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3630,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3631,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3632,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3633,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3634,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3635,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3636,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3637,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3638,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3639,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3640,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3641,35,88,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3642,35,88,'A1','EXPORT',248.46,248.46,'AVAILABLE','2026-12-01 19:43:48'),(3643,35,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3644,35,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3645,35,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3646,35,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3647,35,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3648,35,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3649,35,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3650,35,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3651,35,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3652,35,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3653,35,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3654,35,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3655,35,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3656,35,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3657,35,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3658,35,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3659,35,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3660,35,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3661,35,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3662,35,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3663,35,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3664,35,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3665,35,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3666,35,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3667,35,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3668,35,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3669,35,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3670,35,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3671,35,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3672,35,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3673,35,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3674,35,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3675,35,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3676,35,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3677,35,90,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3678,35,90,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3679,35,90,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3680,35,90,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3681,35,90,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3682,35,90,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3683,35,90,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3684,35,90,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3685,35,90,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3686,35,90,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3687,35,90,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3688,35,90,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3689,35,90,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3690,36,86,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3691,36,89,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3692,36,90,'A1','EXPORT',248.46,248.46,'SHIPPED','2026-12-01 19:43:49'),(3693,37,91,'B','SURPLUS',428.43,257.06,'AVAILABLE','2026-12-01 19:43:53'),(3694,37,91,'B','SURPLUS',428.43,257.06,'AVAILABLE','2026-12-01 19:43:53'),(3695,37,91,'B','SURPLUS',428.43,257.06,'AVAILABLE','2026-12-01 19:43:53'),(3696,37,92,'A2','SURPLUS',428.43,342.74,'RESERVED','2026-12-01 19:44:37'),(3697,37,92,'A2','SURPLUS',428.43,342.74,'AVAILABLE','2026-12-01 19:43:53'),(3698,37,92,'A2','SURPLUS',428.43,342.74,'AVAILABLE','2026-12-01 19:43:53'),(3699,37,93,'A2','SURPLUS',428.43,342.74,'AVAILABLE','2026-12-01 19:43:53'),(3700,37,93,'A2','SURPLUS',428.43,342.74,'AVAILABLE','2026-12-01 19:43:53'),(3701,37,93,'A2','SURPLUS',428.43,342.74,'AVAILABLE','2026-12-01 19:43:53'),(3702,37,95,'B','SURPLUS',428.43,257.06,'AVAILABLE','2026-12-01 19:43:53'),(3703,37,95,'B','SURPLUS',428.43,257.06,'AVAILABLE','2026-12-01 19:43:53'),(3704,37,95,'A2','SURPLUS',428.43,342.74,'SOLD','2026-12-01 19:44:35'),(3705,37,95,'A2','SURPLUS',428.43,342.74,'AVAILABLE','2026-12-01 19:43:53'),(3706,37,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3707,37,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3708,37,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3709,37,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3710,37,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3711,37,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3712,37,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3713,37,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3714,37,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3715,37,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3716,37,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3717,37,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3718,37,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3719,37,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3720,37,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3721,37,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3722,37,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3723,37,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3724,37,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3725,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3726,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3727,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3728,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3729,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3730,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3731,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3732,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3733,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3734,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3735,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3736,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3737,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3738,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3739,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3740,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3741,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3742,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3743,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3744,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3745,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3746,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3747,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3748,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3749,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3750,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3751,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3752,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3753,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3754,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3755,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3756,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3757,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3758,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3759,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3760,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3761,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3762,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3763,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3764,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3765,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3766,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3767,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3768,37,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3769,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3770,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3771,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3772,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3773,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3774,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3775,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3776,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3777,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3778,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3779,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3780,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3781,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3782,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3783,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3784,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3785,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3786,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3787,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3788,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3789,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3790,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3791,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3792,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3793,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3794,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3795,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3796,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3797,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3798,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3799,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3800,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3801,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3802,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3803,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3804,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3805,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3806,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3807,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3808,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3809,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3810,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3811,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3812,37,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3813,37,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3814,37,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3815,37,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3816,37,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3817,37,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3818,37,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3819,37,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3820,37,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3821,37,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3822,37,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3823,37,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3824,37,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3825,37,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3826,37,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3827,37,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3828,37,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3829,37,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3830,37,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3831,37,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3832,37,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3833,37,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3834,37,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3835,37,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3836,37,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3837,37,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3838,37,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3839,37,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3840,37,95,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3841,37,95,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3842,37,95,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3843,37,95,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3844,37,95,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3845,37,95,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3846,37,95,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3847,37,95,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3848,38,91,'B','SURPLUS',428.43,257.06,'AVAILABLE','2026-12-01 19:43:53'),(3849,38,91,'B','SURPLUS',428.43,257.06,'AVAILABLE','2026-12-01 19:43:53'),(3850,38,91,'B','SURPLUS',428.43,257.06,'AVAILABLE','2026-12-01 19:43:53'),(3851,38,92,'B','SURPLUS',428.43,257.06,'AVAILABLE','2026-12-01 19:43:53'),(3852,38,93,'B','SURPLUS',428.43,257.06,'AVAILABLE','2026-12-01 19:43:53'),(3853,38,93,'B','SURPLUS',428.43,257.06,'AVAILABLE','2026-12-01 19:43:53'),(3854,38,93,'B','SURPLUS',428.43,257.06,'AVAILABLE','2026-12-01 19:43:53'),(3855,38,94,'A2','SURPLUS',428.43,342.74,'AVAILABLE','2026-12-01 19:43:53'),(3856,38,94,'A2','SURPLUS',428.43,342.74,'AVAILABLE','2026-12-01 19:43:53'),(3857,38,94,'A2','SURPLUS',428.43,342.74,'AVAILABLE','2026-12-01 19:43:53'),(3858,38,94,'A2','SURPLUS',428.43,342.74,'AVAILABLE','2026-12-01 19:43:53'),(3859,38,94,'A2','SURPLUS',428.43,342.74,'AVAILABLE','2026-12-01 19:43:53'),(3860,38,94,'A2','SURPLUS',428.43,342.74,'AVAILABLE','2026-12-01 19:43:53'),(3861,38,95,'A2','SURPLUS',428.43,342.74,'AVAILABLE','2026-12-01 19:43:53'),(3862,38,95,'A2','SURPLUS',428.43,342.74,'AVAILABLE','2026-12-01 19:43:53'),(3863,38,95,'A2','SURPLUS',428.43,342.74,'AVAILABLE','2026-12-01 19:43:53'),(3864,38,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3865,38,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3866,38,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3867,38,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3868,38,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3869,38,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3870,38,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3871,38,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3872,38,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3873,38,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3874,38,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3875,38,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3876,38,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3877,38,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3878,38,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3879,38,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3880,38,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3881,38,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3882,38,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3883,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3884,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3885,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3886,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3887,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3888,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3889,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3890,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3891,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3892,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3893,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3894,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3895,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3896,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3897,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3898,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3899,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3900,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3901,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3902,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3903,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3904,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3905,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3906,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3907,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3908,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3909,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3910,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3911,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3912,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3913,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3914,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3915,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3916,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3917,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3918,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3919,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3920,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3921,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3922,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3923,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3924,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3925,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3926,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3927,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3928,38,92,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3929,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3930,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3931,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3932,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3933,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3934,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3935,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3936,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3937,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3938,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3939,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3940,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3941,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3942,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3943,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3944,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3945,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3946,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3947,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3948,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3949,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3950,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3951,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3952,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3953,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3954,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3955,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3956,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3957,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3958,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3959,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3960,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3961,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3962,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3963,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3964,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3965,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3966,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3967,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3968,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3969,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3970,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3971,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3972,38,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3973,38,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3974,38,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3975,38,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3976,38,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3977,38,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3978,38,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3979,38,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3980,38,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3981,38,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3982,38,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3983,38,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3984,38,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3985,38,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3986,38,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3987,38,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3988,38,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3989,38,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3990,38,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3991,38,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3992,38,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3993,38,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3994,38,95,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3995,38,95,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3996,38,95,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3997,38,95,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3998,38,95,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(3999,38,95,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(4000,38,95,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(4001,38,95,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(4002,38,95,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(4003,39,91,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(4004,39,92,'A1','EXPORT',428.43,428.43,'AVAILABLE','2026-12-01 19:43:54'),(4005,39,93,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(4006,39,94,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(4007,39,95,'A1','EXPORT',428.43,428.43,'SHIPPED','2026-12-01 19:43:54'),(4008,40,97,'B','SURPLUS',468.66,281.20,'AVAILABLE','2026-12-01 19:43:59'),(4009,40,97,'B','SURPLUS',468.66,281.20,'AVAILABLE','2026-12-01 19:43:59'),(4010,40,97,'B','SURPLUS',468.66,281.20,'AVAILABLE','2026-12-01 19:43:59'),(4011,40,98,'B','SURPLUS',468.66,281.20,'AVAILABLE','2026-12-01 19:43:59'),(4012,40,99,'B','SURPLUS',468.66,281.20,'SOLD','2026-12-01 19:44:32'),(4013,40,99,'B','SURPLUS',468.66,281.20,'SOLD','2026-12-01 19:44:32'),(4014,40,100,'A2','SURPLUS',468.66,374.93,'AVAILABLE','2026-12-01 19:43:59'),(4015,40,100,'A2','SURPLUS',468.66,374.93,'AVAILABLE','2026-12-01 19:43:59'),(4016,40,100,'A2','SURPLUS',468.66,374.93,'AVAILABLE','2026-12-01 19:43:59'),(4017,40,96,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4018,40,96,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4019,40,96,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4020,40,96,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4021,40,96,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4022,40,96,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4023,40,96,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4024,40,96,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4025,40,96,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4026,40,96,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4027,40,96,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4028,40,96,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4029,40,96,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4030,40,96,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4031,40,96,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4032,40,96,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4033,40,96,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4034,40,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4035,40,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4036,40,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4037,40,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4038,40,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4039,40,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4040,40,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4041,40,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4042,40,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4043,40,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4044,40,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4045,40,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4046,40,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4047,40,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4048,40,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4049,40,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4050,40,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4051,40,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4052,40,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4053,40,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4054,40,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4055,40,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4056,40,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4057,40,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4058,40,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4059,40,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4060,40,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4061,40,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4062,40,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4063,40,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4064,40,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4065,40,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4066,40,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4067,40,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4068,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4069,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4070,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4071,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4072,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4073,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4074,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4075,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4076,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4077,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4078,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4079,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4080,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4081,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4082,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4083,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4084,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4085,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4086,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4087,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4088,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4089,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4090,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4091,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4092,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4093,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4094,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4095,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4096,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4097,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4098,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4099,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4100,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4101,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4102,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4103,40,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4104,40,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4105,40,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4106,40,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4107,40,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4108,40,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4109,40,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4110,40,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4111,40,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4112,40,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4113,40,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4114,40,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4115,40,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4116,40,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4117,40,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4118,40,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4119,40,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4120,40,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4121,40,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4122,40,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4123,40,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4124,40,100,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4125,40,100,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4126,40,100,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4127,40,100,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4128,40,100,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4129,40,100,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4130,40,100,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4131,40,100,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4132,40,100,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4133,41,96,'B','SURPLUS',468.66,281.20,'AVAILABLE','2026-12-01 19:43:59'),(4134,41,96,'B','SURPLUS',468.66,281.20,'AVAILABLE','2026-12-01 19:43:59'),(4135,41,97,'A2','SURPLUS',468.66,374.93,'AVAILABLE','2026-12-01 19:43:59'),(4136,41,97,'A2','SURPLUS',468.66,374.93,'AVAILABLE','2026-12-01 19:43:59'),(4137,41,97,'A2','SURPLUS',468.66,374.93,'AVAILABLE','2026-12-01 19:43:59'),(4138,41,99,'B','SURPLUS',468.66,281.20,'AVAILABLE','2026-12-01 19:43:59'),(4139,41,99,'B','SURPLUS',468.66,281.20,'AVAILABLE','2026-12-01 19:43:59'),(4140,41,99,'B','SURPLUS',468.66,281.20,'AVAILABLE','2026-12-01 19:43:59'),(4141,41,100,'B','SURPLUS',468.66,281.20,'AVAILABLE','2026-12-01 19:43:59'),(4142,41,100,'B','SURPLUS',468.66,281.20,'AVAILABLE','2026-12-01 19:43:59'),(4143,41,100,'B','SURPLUS',468.66,281.20,'AVAILABLE','2026-12-01 19:43:59'),(4144,41,96,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4145,41,96,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4146,41,96,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4147,41,96,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4148,41,96,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4149,41,96,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4150,41,96,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4151,41,96,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4152,41,96,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4153,41,96,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4154,41,96,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4155,41,96,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4156,41,96,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4157,41,96,'A1','EXPORT',468.66,468.66,'AVAILABLE','2026-12-01 19:43:59'),(4158,41,96,'A1','EXPORT',468.66,468.66,'AVAILABLE','2026-12-01 19:43:59'),(4159,41,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4160,41,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4161,41,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4162,41,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4163,41,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4164,41,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4165,41,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4166,41,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4167,41,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4168,41,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4169,41,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4170,41,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4171,41,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4172,41,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4173,41,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4174,41,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4175,41,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4176,41,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4177,41,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4178,41,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4179,41,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4180,41,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4181,41,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4182,41,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4183,41,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4184,41,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4185,41,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4186,41,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4187,41,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4188,41,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4189,41,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4190,41,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4191,41,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4192,41,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4193,41,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4194,41,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4195,41,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4196,41,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4197,41,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4198,41,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4199,41,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4200,41,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4201,41,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4202,41,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4203,41,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4204,41,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4205,41,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4206,41,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4207,41,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4208,41,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4209,41,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4210,41,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4211,41,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4212,41,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4213,41,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4214,41,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4215,41,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4216,41,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4217,41,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4218,41,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4219,41,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4220,41,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4221,41,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4222,41,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4223,41,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4224,41,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4225,41,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4226,41,98,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4227,41,98,'A1','EXPORT',468.66,468.66,'AVAILABLE','2026-12-01 19:43:59'),(4228,41,98,'A1','EXPORT',468.66,468.66,'AVAILABLE','2026-12-01 19:43:59'),(4229,41,98,'A1','EXPORT',468.66,468.66,'AVAILABLE','2026-12-01 19:43:59'),(4230,41,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4231,41,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4232,41,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4233,41,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4234,41,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4235,41,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4236,41,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4237,41,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4238,41,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4239,41,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4240,41,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4241,41,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4242,41,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4243,41,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4244,41,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4245,41,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4246,41,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4247,41,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4248,41,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4249,41,100,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4250,41,100,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4251,41,100,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4252,41,100,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4253,41,100,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4254,41,100,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4255,41,100,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4256,41,100,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4257,41,100,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4258,42,96,'A1','EXPORT',468.66,468.66,'AVAILABLE','2026-12-01 19:43:59'),(4259,42,97,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4260,42,98,'A1','EXPORT',468.66,468.66,'AVAILABLE','2026-12-01 19:43:59'),(4261,42,99,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4262,42,100,'A1','EXPORT',468.66,468.66,'SHIPPED','2026-12-01 19:44:00'),(4263,43,102,'A2','SURPLUS',888.35,710.68,'SOLD','2026-12-01 19:44:35'),(4264,43,102,'A2','SURPLUS',888.35,710.68,'AVAILABLE','2026-12-01 19:44:34'),(4265,43,102,'A2','SURPLUS',888.35,710.68,'AVAILABLE','2026-12-01 19:44:34'),(4266,43,105,'B','SURPLUS',888.35,533.01,'AVAILABLE','2026-12-01 19:44:03'),(4267,43,105,'B','SURPLUS',888.35,533.01,'AVAILABLE','2026-12-01 19:44:03'),(4268,43,105,'B','SURPLUS',888.35,533.01,'AVAILABLE','2026-12-01 19:44:03'),(4269,43,105,'B','SURPLUS',888.35,533.01,'AVAILABLE','2026-12-01 19:44:03'),(4270,43,105,'B','SURPLUS',888.35,533.01,'AVAILABLE','2026-12-01 19:44:03'),(4271,43,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4272,43,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4273,43,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4274,43,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4275,43,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4276,43,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4277,43,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4278,43,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4279,43,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4280,43,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4281,43,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4282,43,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4283,43,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4284,43,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4285,43,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4286,43,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4287,43,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4288,43,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4289,43,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4290,43,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4291,43,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4292,43,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4293,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4294,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4295,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4296,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4297,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4298,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4299,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4300,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4301,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4302,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4303,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4304,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4305,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4306,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4307,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4308,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4309,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4310,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4311,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4312,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4313,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4314,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4315,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4316,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4317,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4318,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4319,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4320,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4321,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4322,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4323,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4324,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4325,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4326,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4327,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4328,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4329,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4330,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4331,43,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4332,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4333,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4334,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4335,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4336,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4337,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4338,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4339,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4340,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4341,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4342,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4343,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4344,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4345,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4346,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4347,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4348,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4349,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4350,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4351,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4352,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4353,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4354,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4355,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4356,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4357,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4358,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4359,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4360,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4361,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4362,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4363,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4364,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4365,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4366,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4367,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4368,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4369,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4370,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4371,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4372,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4373,43,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4374,43,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4375,43,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4376,43,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4377,43,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4378,43,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4379,43,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4380,43,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4381,43,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4382,43,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4383,43,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4384,43,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4385,43,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4386,43,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4387,43,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4388,43,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4389,43,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4390,43,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4391,43,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4392,43,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4393,43,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4394,43,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4395,43,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4396,43,105,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4397,43,105,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4398,43,105,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4399,43,105,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4400,43,105,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4401,43,105,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4402,43,105,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4403,44,103,'B','SURPLUS',888.35,533.01,'AVAILABLE','2026-12-01 19:44:03'),(4404,44,103,'B','SURPLUS',888.35,533.01,'AVAILABLE','2026-12-01 19:44:03'),(4405,44,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4406,44,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4407,44,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4408,44,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4409,44,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4410,44,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4411,44,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4412,44,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4413,44,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4414,44,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4415,44,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4416,44,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4417,44,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4418,44,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4419,44,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4420,44,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4421,44,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4422,44,101,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4423,44,101,'A1','EXPORT',888.35,888.35,'AVAILABLE','2026-12-01 19:44:03'),(4424,44,101,'A1','EXPORT',888.35,888.35,'AVAILABLE','2026-12-01 19:44:03'),(4425,44,101,'A1','EXPORT',888.35,888.35,'AVAILABLE','2026-12-01 19:44:03'),(4426,44,101,'A1','EXPORT',888.35,888.35,'AVAILABLE','2026-12-01 19:44:03'),(4427,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4428,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4429,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4430,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4431,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4432,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4433,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4434,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4435,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4436,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4437,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4438,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4439,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4440,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4441,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4442,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4443,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4444,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4445,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4446,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4447,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4448,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4449,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4450,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4451,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4452,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4453,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4454,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4455,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4456,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4457,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4458,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4459,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4460,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4461,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4462,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4463,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4464,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4465,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4466,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4467,44,102,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4468,44,102,'A1','EXPORT',888.35,888.35,'AVAILABLE','2026-12-01 19:44:03'),(4469,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4470,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4471,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4472,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4473,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4474,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4475,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4476,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4477,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4478,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4479,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4480,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4481,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4482,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4483,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4484,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4485,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4486,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4487,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4488,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4489,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4490,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4491,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4492,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4493,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4494,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4495,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4496,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4497,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4498,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4499,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4500,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4501,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4502,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4503,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4504,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4505,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4506,44,103,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4507,44,103,'A1','EXPORT',888.35,888.35,'AVAILABLE','2026-12-01 19:44:03'),(4508,44,103,'A1','EXPORT',888.35,888.35,'AVAILABLE','2026-12-01 19:44:03'),(4509,44,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4510,44,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4511,44,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4512,44,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4513,44,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4514,44,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4515,44,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4516,44,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4517,44,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4518,44,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4519,44,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4520,44,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4521,44,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4522,44,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4523,44,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4524,44,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4525,44,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4526,44,104,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4527,44,104,'A1','EXPORT',888.35,888.35,'AVAILABLE','2026-12-01 19:44:03'),(4528,44,104,'A1','EXPORT',888.35,888.35,'AVAILABLE','2026-12-01 19:44:03'),(4529,44,104,'A1','EXPORT',888.35,888.35,'AVAILABLE','2026-12-01 19:44:03'),(4530,44,104,'A1','EXPORT',888.35,888.35,'AVAILABLE','2026-12-01 19:44:03'),(4531,44,105,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4532,44,105,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4533,44,105,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4534,44,105,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4535,44,105,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4536,44,105,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4537,44,105,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4538,44,105,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4539,44,105,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4540,44,105,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4541,44,105,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4542,44,105,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4543,45,101,'A1','EXPORT',888.35,888.35,'AVAILABLE','2026-12-01 19:44:04'),(4544,45,102,'A1','EXPORT',888.35,888.35,'AVAILABLE','2026-12-01 19:44:04'),(4545,45,103,'A1','EXPORT',888.35,888.35,'AVAILABLE','2026-12-01 19:44:04'),(4546,45,104,'A1','EXPORT',888.35,888.35,'AVAILABLE','2026-12-01 19:44:04'),(4547,45,105,'A1','EXPORT',888.35,888.35,'SHIPPED','2026-12-01 19:44:04'),(4548,46,106,'B','SURPLUS',1110.02,666.01,'AVAILABLE','2026-12-01 19:44:34'),(4549,46,106,'B','SURPLUS',1110.02,666.01,'AVAILABLE','2026-12-01 19:44:08'),(4550,46,106,'B','SURPLUS',1110.02,666.01,'AVAILABLE','2026-12-01 19:44:08'),(4551,46,107,'A2','SURPLUS',1110.02,888.02,'RESERVED','2026-12-01 19:44:37'),(4552,46,107,'A2','SURPLUS',1110.02,888.02,'RESERVED','2026-12-01 19:44:37'),(4553,46,108,'B','SURPLUS',1110.02,666.01,'AVAILABLE','2026-12-01 19:44:08'),(4554,46,108,'A2','SURPLUS',1110.02,888.02,'AVAILABLE','2026-12-01 19:44:08'),(4555,46,109,'B','SURPLUS',1110.02,666.01,'AVAILABLE','2026-12-01 19:44:08'),(4556,46,110,'B','SURPLUS',1110.02,666.01,'SOLD','2026-12-01 19:44:30'),(4557,46,110,'B','SURPLUS',1110.02,666.01,'AVAILABLE','2026-12-01 19:44:08'),(4558,46,110,'B','SURPLUS',1110.02,666.01,'AVAILABLE','2026-12-01 19:44:08'),(4559,46,110,'A2','SURPLUS',1110.02,888.02,'AVAILABLE','2026-12-01 19:44:08'),(4560,46,106,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4561,46,106,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4562,46,106,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4563,46,106,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4564,46,106,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4565,46,106,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4566,46,106,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4567,46,106,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4568,46,106,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4569,46,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4570,46,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4571,46,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4572,46,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4573,46,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4574,46,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4575,46,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4576,46,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4577,46,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4578,46,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4579,46,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4580,46,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4581,46,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4582,46,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4583,46,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4584,46,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4585,46,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4586,46,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4587,46,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4588,46,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4589,46,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4590,46,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4591,46,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4592,46,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4593,46,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4594,46,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4595,46,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4596,46,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4597,46,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4598,46,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4599,46,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4600,46,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4601,46,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4602,46,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4603,46,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4604,46,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4605,46,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4606,46,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4607,46,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4608,46,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4609,46,109,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4610,46,109,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4611,46,109,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4612,46,109,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4613,46,109,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4614,46,109,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4615,46,109,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4616,46,109,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4617,46,109,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4618,46,109,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4619,46,109,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4620,46,109,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4621,46,109,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4622,46,109,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4623,46,109,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4624,46,109,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4625,46,110,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4626,46,110,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4627,46,110,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4628,47,107,'A2','SURPLUS',1110.02,888.02,'RESERVED','2026-12-01 19:44:37'),(4629,47,106,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4630,47,106,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4631,47,106,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4632,47,106,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4633,47,106,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4634,47,106,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4635,47,106,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4636,47,106,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4637,47,106,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4638,47,106,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4639,47,106,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4640,47,106,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4641,47,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4642,47,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4643,47,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4644,47,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4645,47,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4646,47,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4647,47,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4648,47,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4649,47,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4650,47,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4651,47,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4652,47,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4653,47,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4654,47,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4655,47,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4656,47,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4657,47,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4658,47,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4659,47,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4660,47,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4661,47,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4662,47,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4663,47,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4664,47,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4665,47,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4666,47,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4667,47,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4668,47,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4669,47,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4670,47,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4671,47,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4672,47,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4673,47,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4674,47,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4675,47,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4676,47,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4677,47,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4678,47,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4679,47,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4680,47,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4681,47,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4682,47,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4683,47,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4684,47,109,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4685,47,109,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4686,47,109,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4687,47,109,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4688,47,109,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4689,47,109,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4690,47,109,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4691,47,109,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4692,47,109,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4693,47,109,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4694,47,109,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4695,47,109,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4696,47,109,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4697,47,109,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4698,47,109,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4699,47,109,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4700,47,109,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4701,47,110,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4702,47,110,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4703,47,110,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4704,47,110,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4705,47,110,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4706,47,110,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4707,47,110,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:08'),(4708,48,106,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:09'),(4709,48,107,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:09'),(4710,48,108,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:09'),(4711,48,109,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:09'),(4712,48,110,'A1','EXPORT',1110.02,1110.02,'AVAILABLE','2026-12-01 19:44:09'),(4713,49,111,'C','SURPLUS',588.06,235.22,'SOLD','2026-12-01 19:44:32'),(4714,49,111,'C','SURPLUS',588.06,235.22,'SOLD','2026-12-01 19:44:32'),(4715,49,112,'B','SURPLUS',588.06,352.84,'AVAILABLE','2026-12-01 19:44:12'),(4716,49,112,'B','SURPLUS',588.06,352.84,'AVAILABLE','2026-12-01 19:44:12'),(4717,49,113,'B','SURPLUS',588.06,352.84,'AVAILABLE','2026-12-01 19:44:12'),(4718,49,115,'C','SURPLUS',588.06,235.22,'AVAILABLE','2026-12-01 19:44:12'),(4719,49,111,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4720,49,111,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4721,49,111,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4722,49,111,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4723,49,111,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4724,49,111,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4725,49,111,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4726,49,111,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4727,49,111,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4728,49,111,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4729,49,111,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4730,49,111,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4731,49,111,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4732,49,111,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4733,49,111,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4734,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4735,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4736,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4737,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4738,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4739,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4740,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4741,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4742,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4743,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4744,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4745,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4746,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4747,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4748,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4749,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4750,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4751,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4752,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4753,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4754,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4755,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4756,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4757,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4758,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4759,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4760,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4761,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4762,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4763,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4764,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4765,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4766,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4767,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4768,49,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4769,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4770,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4771,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4772,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4773,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4774,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4775,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4776,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4777,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4778,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4779,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4780,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4781,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4782,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4783,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4784,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4785,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4786,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4787,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4788,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4789,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4790,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4791,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4792,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4793,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4794,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4795,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4796,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4797,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4798,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4799,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4800,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4801,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4802,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4803,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4804,49,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4805,49,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4806,49,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4807,49,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4808,49,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4809,49,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4810,49,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4811,49,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4812,49,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4813,49,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4814,49,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4815,49,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4816,49,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4817,49,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4818,49,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4819,49,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4820,49,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4821,49,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4822,49,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4823,49,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4824,49,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4825,49,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4826,49,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4827,49,115,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4828,49,115,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4829,49,115,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4830,49,115,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4831,49,115,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4832,49,115,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4833,49,115,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4834,49,115,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4835,49,115,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4836,49,115,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4837,49,115,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:12'),(4838,50,111,'A2','SURPLUS',588.06,470.45,'AVAILABLE','2026-12-01 19:44:13'),(4839,50,111,'B','SURPLUS',588.06,352.84,'SOLD','2026-12-01 19:44:33'),(4840,50,112,'B','SURPLUS',588.06,352.84,'AVAILABLE','2026-12-01 19:44:13'),(4841,50,112,'B','SURPLUS',588.06,352.84,'AVAILABLE','2026-12-01 19:44:13'),(4842,50,112,'B','SURPLUS',588.06,352.84,'AVAILABLE','2026-12-01 19:44:13'),(4843,50,115,'A2','SURPLUS',588.06,470.45,'AVAILABLE','2026-12-01 19:44:13'),(4844,50,111,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4845,50,111,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4846,50,111,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4847,50,111,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4848,50,111,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4849,50,111,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4850,50,111,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4851,50,111,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4852,50,111,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4853,50,111,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4854,50,111,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4855,50,111,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4856,50,111,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4857,50,111,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4858,50,111,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4859,50,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4860,50,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4861,50,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4862,50,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4863,50,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4864,50,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4865,50,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4866,50,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4867,50,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4868,50,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4869,50,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4870,50,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4871,50,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4872,50,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4873,50,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4874,50,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4875,50,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4876,50,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4877,50,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4878,50,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4879,50,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4880,50,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4881,50,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4882,50,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4883,50,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4884,50,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4885,50,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4886,50,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4887,50,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4888,50,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4889,50,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4890,50,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4891,50,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4892,50,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4893,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4894,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4895,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4896,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4897,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4898,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4899,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4900,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4901,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4902,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4903,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4904,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4905,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4906,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4907,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4908,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4909,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4910,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4911,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4912,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4913,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4914,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4915,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4916,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4917,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4918,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4919,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4920,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4921,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4922,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4923,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4924,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4925,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4926,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4927,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4928,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4929,50,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4930,50,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4931,50,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4932,50,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4933,50,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4934,50,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4935,50,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4936,50,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4937,50,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4938,50,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4939,50,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4940,50,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4941,50,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4942,50,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4943,50,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4944,50,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4945,50,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4946,50,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4947,50,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4948,50,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4949,50,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4950,50,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4951,50,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4952,50,115,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4953,50,115,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4954,50,115,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4955,50,115,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4956,50,115,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4957,50,115,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4958,50,115,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4959,50,115,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4960,50,115,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4961,50,115,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4962,50,115,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4963,51,111,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4964,51,112,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4965,51,113,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4966,51,114,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4967,51,115,'A1','EXPORT',588.06,588.06,'AVAILABLE','2026-12-01 19:44:13'),(4968,52,117,'C','SURPLUS',739.65,295.86,'SOLD','2026-12-01 19:44:30'),(4969,52,117,'C','SURPLUS',739.65,295.86,'AVAILABLE','2026-12-01 19:44:17'),(4970,52,117,'C','SURPLUS',739.65,295.86,'AVAILABLE','2026-12-01 19:44:17'),(4971,52,117,'C','SURPLUS',739.65,295.86,'AVAILABLE','2026-12-01 19:44:17'),(4972,52,118,'A2','SURPLUS',739.65,591.72,'AVAILABLE','2026-12-01 19:44:17'),(4973,52,118,'A2','SURPLUS',739.65,591.72,'AVAILABLE','2026-12-01 19:44:17'),(4974,52,120,'B','SURPLUS',739.65,443.79,'SOLD','2026-12-01 19:44:32'),(4975,52,120,'B','SURPLUS',739.65,443.79,'SOLD','2026-12-01 19:44:32'),(4976,52,116,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(4977,52,116,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(4978,52,116,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(4979,52,116,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(4980,52,116,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(4981,52,116,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(4982,52,116,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(4983,52,116,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(4984,52,116,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(4985,52,116,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(4986,52,117,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(4987,52,117,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(4988,52,117,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(4989,52,117,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(4990,52,117,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(4991,52,117,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(4992,52,117,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(4993,52,117,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(4994,52,117,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(4995,52,117,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(4996,52,117,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(4997,52,117,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(4998,52,117,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(4999,52,117,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5000,52,117,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5001,52,118,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5002,52,118,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5003,52,118,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5004,52,118,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5005,52,118,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5006,52,118,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5007,52,118,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5008,52,118,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5009,52,118,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5010,52,118,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5011,52,118,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5012,52,118,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5013,52,118,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5014,52,118,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5015,52,118,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5016,52,118,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5017,52,118,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5018,52,119,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5019,52,119,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5020,52,119,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5021,52,119,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5022,52,119,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5023,52,119,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5024,52,119,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5025,52,119,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5026,52,119,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5027,52,119,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5028,52,120,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5029,52,120,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5030,52,120,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5031,53,116,'A2','SURPLUS',739.65,591.72,'AVAILABLE','2026-12-01 19:44:17'),(5032,53,116,'A2','SURPLUS',739.65,591.72,'AVAILABLE','2026-12-01 19:44:17'),(5033,53,116,'A2','SURPLUS',739.65,591.72,'AVAILABLE','2026-12-01 19:44:17'),(5034,53,118,'A2','SURPLUS',739.65,591.72,'AVAILABLE','2026-12-01 19:44:17'),(5035,53,118,'A2','SURPLUS',739.65,591.72,'AVAILABLE','2026-12-01 19:44:17'),(5036,53,118,'A2','SURPLUS',739.65,591.72,'AVAILABLE','2026-12-01 19:44:17'),(5037,53,119,'B','SURPLUS',739.65,443.79,'AVAILABLE','2026-12-01 19:44:17'),(5038,53,119,'B','SURPLUS',739.65,443.79,'AVAILABLE','2026-12-01 19:44:17'),(5039,53,119,'B','SURPLUS',739.65,443.79,'AVAILABLE','2026-12-01 19:44:17'),(5040,53,116,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5041,53,116,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5042,53,116,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5043,53,116,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5044,53,116,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5045,53,116,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5046,53,116,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5047,53,117,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5048,53,117,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5049,53,117,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5050,53,117,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5051,53,117,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5052,53,117,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5053,53,117,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5054,53,117,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5055,53,117,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5056,53,117,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5057,53,117,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5058,53,117,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5059,53,117,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5060,53,117,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5061,53,117,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5062,53,117,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5063,53,117,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5064,53,117,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5065,53,117,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5066,53,118,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5067,53,118,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5068,53,118,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5069,53,118,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5070,53,118,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5071,53,118,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5072,53,118,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5073,53,118,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5074,53,118,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5075,53,118,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5076,53,118,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5077,53,118,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5078,53,118,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5079,53,118,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5080,53,118,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5081,53,118,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5082,53,119,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5083,53,119,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5084,53,119,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5085,53,119,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5086,53,119,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5087,53,119,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5088,53,119,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5089,53,120,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5090,53,120,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5091,53,120,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5092,53,120,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5093,53,120,'A1','EXPORT',739.65,739.65,'AVAILABLE','2026-12-01 19:44:17'),(5094,54,121,'A2','SURPLUS',247.00,197.60,'AVAILABLE','2026-12-05 05:54:49'),(5095,54,121,'B','SURPLUS',247.00,148.20,'AVAILABLE','2026-12-05 05:54:49'),(5096,54,121,'C','SURPLUS',247.00,98.80,'AVAILABLE','2026-12-05 05:54:49'),(5097,54,121,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5098,54,121,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5099,54,121,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5100,54,121,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5101,54,121,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5102,54,121,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5103,54,121,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5104,54,122,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5105,54,122,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5106,54,122,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5107,54,122,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5108,54,122,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5109,54,122,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5110,54,122,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5111,54,122,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5112,54,122,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5113,54,122,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5114,54,123,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5115,54,123,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5116,54,123,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5117,54,123,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5118,54,123,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5119,54,123,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5120,54,123,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5121,54,123,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5122,54,123,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5123,54,123,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5124,54,124,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5125,54,124,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5126,54,124,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5127,54,124,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5128,54,124,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5129,54,124,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5130,54,124,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5131,54,124,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5132,54,124,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5133,54,124,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5134,54,125,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5135,54,125,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5136,54,125,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5137,54,125,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5138,54,125,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5139,54,125,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5140,54,125,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5141,54,125,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5142,54,125,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49'),(5143,54,125,'A1','EXPORT',247.00,247.00,'AVAILABLE','2026-12-05 05:54:49');
/*!40000 ALTER TABLE `graded_items` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `grades`
--

DROP TABLE IF EXISTS `grades`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `grades` (
  `grade_code` varchar(2) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `description` varchar(120) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `destination` enum('EXPORT','SURPLUS') CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  PRIMARY KEY (`grade_code`),
  UNIQUE KEY `grade_code` (`grade_code`,`destination`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `grades`
--

LOCK TABLES `grades` WRITE;
/*!40000 ALTER TABLE `grades` DISABLE KEYS */;
INSERT INTO `grades` VALUES ('A1','Perfect - export quality','EXPORT'),('A2','Very minor defect','SURPLUS'),('B','Visible defect','SURPLUS'),('C','Major defect','SURPLUS');
/*!40000 ALTER TABLE `grades` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `inquiries`
--

DROP TABLE IF EXISTS `inquiries`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `inquiries` (
  `inquiry_id` bigint NOT NULL AUTO_INCREMENT,
  `buyer_id` bigint NOT NULL,
  `created_by` bigint NOT NULL,
  `style_name` varchar(120) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `quantity` int NOT NULL,
  `target_price` decimal(12,2) DEFAULT NULL,
  `status` enum('Open','Quoted','Converted','Closed') CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL DEFAULT 'Open',
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`inquiry_id`),
  KEY `buyer_id` (`buyer_id`),
  KEY `created_by` (`created_by`),
  CONSTRAINT `inquiries_ibfk_1` FOREIGN KEY (`buyer_id`) REFERENCES `buyers` (`buyer_id`),
  CONSTRAINT `inquiries_ibfk_2` FOREIGN KEY (`created_by`) REFERENCES `users` (`user_id`),
  CONSTRAINT `inquiries_chk_1` CHECK ((`quantity` > 0)),
  CONSTRAINT `inquiries_chk_2` CHECK (((`target_price` is null) or (`target_price` >= 0)))
) ENGINE=InnoDB AUTO_INCREMENT=90 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `inquiries`
--

LOCK TABLES `inquiries` WRITE;
/*!40000 ALTER TABLE `inquiries` DISABLE KEYS */;
INSERT INTO `inquiries` VALUES (68,39,86,'Plain Polo Charcoal',300,370.00,'Converted','2026-11-27 17:33:55'),(69,39,86,'Demo100',200,750.00,'Quoted','2026-12-01 18:39:02'),(70,39,86,'Classic Crew Tee',400,NULL,'Converted','2026-09-27 09:50:00'),(71,39,86,'Harbour Polo',290,NULL,'Converted','2026-10-05 11:09:00'),(72,39,86,'Oxford Office Shirt',230,NULL,'Converted','2026-10-09 10:29:00'),(73,39,86,'Winter Fleece Hoodie',260,NULL,'Converted','2026-10-19 06:29:00'),(74,39,86,'Denim Work Jacket',140,NULL,'Converted','2026-10-31 08:08:00'),(75,39,86,'Everyday Chino Pant',230,NULL,'Converted','2026-11-05 08:21:00'),(76,39,86,'Crewneck Sweatshirt',260,NULL,'Converted','2026-11-11 06:34:00'),(77,39,86,'Sport Jersey Tee',290,NULL,'Converted','2026-11-15 04:03:00'),(78,39,86,'Cargo Shorts',170,NULL,'Converted','2026-11-19 10:45:00'),(79,39,86,'Club Polo',200,NULL,'Converted','2026-11-22 10:11:00'),(80,39,86,'Pocket Tee',160,NULL,'Converted','2026-11-25 08:23:00'),(81,39,86,'Rain Jacket',130,NULL,'Converted','2026-11-27 11:51:00'),(82,39,86,'Linen Look Shirt',160,NULL,'Converted','2026-11-28 07:49:00'),(83,39,86,'Basic Shorts',200,NULL,'Converted','2026-11-09 11:44:00'),(84,39,86,'Summer Tee Pack',500,NULL,'Open','2026-11-30 03:28:00'),(85,39,86,'Team Hoodie',140,NULL,'Open','2026-12-01 06:29:00'),(86,39,86,'Kids Polo',130,NULL,'Open','2026-12-01 19:39:28'),(87,39,86,'Logo Polo',240,NULL,'Quoted','2026-12-01 07:06:00'),(88,39,86,'Festival Tee',290,NULL,'Open','2026-11-23 09:41:00'),(89,39,86,'Sequin Party Shirt',60,NULL,'Closed','2026-11-18 07:27:00');
/*!40000 ALTER TABLE `inquiries` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `inquiry_designs`
--

DROP TABLE IF EXISTS `inquiry_designs`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `inquiry_designs` (
  `inquiry_id` bigint NOT NULL,
  `garment` varchar(30) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `fabric` varchar(40) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `color_name` varchar(40) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `color_hex` char(7) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `print_method` varchar(30) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `est_unit_price` decimal(10,2) NOT NULL,
  `est_total` decimal(14,2) NOT NULL,
  `wanted_delivery` date DEFAULT NULL,
  `design_file` mediumtext CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci,
  `design_file_name` varchar(120) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  PRIMARY KEY (`inquiry_id`),
  CONSTRAINT `inquiry_designs_ibfk_1` FOREIGN KEY (`inquiry_id`) REFERENCES `inquiries` (`inquiry_id`) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `inquiry_designs`
--

LOCK TABLES `inquiry_designs` WRITE;
/*!40000 ALTER TABLE `inquiry_designs` DISABLE KEYS */;
INSERT INTO `inquiry_designs` VALUES (68,'polo','cotton','Charcoal','#45484d','none',382.95,114885.00,'2026-12-31',NULL,NULL),(69,'hoodie','cotton','Black','#000000','none',753.83,150766.00,'2027-01-01',NULL,NULL),(70,'tshirt','cotton','White','#ffffff','screen_print',250.63,100252.00,'2026-11-13',NULL,NULL),(71,'polo','cotton','Navy Blue','#000080','embroidery',428.44,124247.60,'2026-11-21',NULL,NULL),(72,'shirt','cotton_poly','Blue','#0000ff','none',481.22,110680.60,'2026-11-25',NULL,NULL),(73,'hoodie','fleece','Grey','#808080','screen_print',912.14,237156.40,'2026-12-05',NULL,NULL),(74,'jacket','cotton','Blue','#0000ff','embroidery',1119.75,156765.00,'2026-12-17',NULL,NULL),(75,'pant','cotton','Beige','#f5f5dc','none',582.98,134085.40,'2026-12-22',NULL,NULL),(76,'sweatshirt','fleece','Black','#000000','screen_print',739.64,192306.40,'2026-12-28',NULL,NULL),(77,'tshirt','polyester','Red','#ff0000','screen_print',253.62,73549.80,'2027-01-01',NULL,NULL),(78,'shorts','cotton','Green','#008000','none',384.12,65300.40,'2027-01-05',NULL,NULL),(79,'polo','cotton_poly','Red','#ff0000','embroidery',410.66,82132.00,'2027-01-08',NULL,NULL),(80,'tshirt','cotton','Yellow','#ffff00','none',263.46,42153.60,'2027-01-11',NULL,NULL),(81,'jacket','polyester','Black','#000000','embroidery',954.85,124130.50,'2027-01-13',NULL,NULL),(82,'shirt','cotton','Beige','#f5f5dc','none',505.01,80801.60,'2027-01-14',NULL,NULL),(83,'shorts','cotton','Grey','#808080','none',385.35,77070.00,'2026-12-26',NULL,NULL),(84,'tshirt','cotton','White','#ffffff','screen_print',246.06,123030.00,'2027-01-11',NULL,NULL),(85,'hoodie','fleece','Navy Blue','#000080','screen_print',894.74,125263.60,'2027-01-11',NULL,NULL),(86,'polo','cotton','Green','#008000','none',406.65,52864.50,'2027-01-11',NULL,NULL),(87,'polo','cotton_poly','White','#ffffff','embroidery',398.67,95680.80,'2027-01-11',NULL,NULL),(88,'tshirt','polyester','Yellow','#ffff00','none',233.27,67648.30,'2027-01-11',NULL,NULL),(89,'shirt','polyester','Black','#000000','none',466.90,28014.00,'2027-01-11',NULL,NULL);
/*!40000 ALTER TABLE `inquiry_designs` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `inquiry_prints`
--

DROP TABLE IF EXISTS `inquiry_prints`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `inquiry_prints` (
  `inquiry_id` bigint NOT NULL,
  `position` varchar(20) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `kind` enum('logo','text') CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `print_text` varchar(40) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `logo` mediumtext CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci,
  PRIMARY KEY (`inquiry_id`,`position`),
  CONSTRAINT `inquiry_prints_ibfk_1` FOREIGN KEY (`inquiry_id`) REFERENCES `inquiries` (`inquiry_id`) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `inquiry_prints`
--

LOCK TABLES `inquiry_prints` WRITE;
/*!40000 ALTER TABLE `inquiry_prints` DISABLE KEYS */;
INSERT INTO `inquiry_prints` VALUES (70,'left_chest','logo',NULL,'data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAADAAAAAwCAYAAABXAvmHAAABAUlEQVR4nO3XwRGDMAxEUYpIOSkxFXNxGkisXe1i4UEH3xLrP8wwcIwxjp1XeUADqgMa4Nro9f4Mdt0CkAl3QkrDHRBr/Hme8HIhloe7IVI8GpiF2ABoPHO/uxA0QA1nITIgGuh4+kR7pgEr4lVE+tZxxiMzaMBs8yvikTlpwKr4aB4MqLr6mVO43dVnT6EBDWgACFgZP5v93BNoQAOeCqhAyO9C1acgv41WnoLte2B2Clt8kUWnsMU38SpENh4CRLeSioj2i9pogAuC/t8CYBC/otDfsfEU4B8CDWTC0Xga4ISo4RJghlBWpiMNcEKU+TJAgTjm2gBVqzygAdUB6voCNHafaJxgTSoAAAAASUVORK5CYII='),(71,'left_chest','text','HARBOUR',NULL),(73,'back_center','text','NILOY & CO',NULL),(73,'front_center','logo',NULL,'data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAADAAAAAwCAYAAABXAvmHAAAA/0lEQVR4nO3XQRKDMAxDUY7D/aenyya9QBtLlohh8CK7Nv6PMAwcc87jyas8oAHVAQ1wbfQ5z8muWwAy4U5IabgDYo0fY8DLhdge7oZI8WhgFmIDoPHM/e5C0AA1nIXIgGig4+kT7ZkG7IhXEelbxxmPzKABq82viEfmpAG74qN5MKDq6mdO4XZXnz2FBjSgASBgZ/xq9ntPoAENeCugAiG/C1Wfgvw2WnkKtu+B1Sk84ossOoVHfBPvQmTjIUB0K6mIaL+ojQa4IOj/LQAG8SsK/R0bTwH+IdBAJhyNpwFOiBouAVYIZWU60gAnRJkvAxSIY64NULXKAxpQHaCuLzXsNt/Ymfb9AAAAAElFTkSuQmCC'),(74,'back_center','text','WORKWEAR',NULL),(76,'front_center','text','DHAKA 1971',NULL),(77,'front_center','logo',NULL,'data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAADAAAAAwCAYAAABXAvmHAAABAUlEQVR4nO3XwRGDMAxEUYpI/5NyUhMXp4HE2tUuFh508C2x/sMMA8cY49h5lQc0oDqgAa6NPu/XYNctAJlwJ6Q03AGxxp/nCS8XYnm4GyLFo4FZiA2AxjP3uwtBA9RwFiIDooGOp0+0ZxqwIl5FpG8dZzwygwbMNr8iHpmTBqyKj+bBgKqrnzmF21199hQa0IAGgICV8bPZzz2BBjTgqYAKhPwuVH0K8tto5SnYvgdmp7DFF1l0Clt8E69CZOMhQHQrqYhov6iNBrgg6P8tAAbxKwr9HRtPAf4h0EAmHI2nAU6IGi4BZghlZTrSACdEmS8DFIhjrg1QtcoDGlAdoK4vSKX9Jgxxu+kAAAAASUVORK5CYII='),(79,'left_chest','logo',NULL,'data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAADAAAAAwCAYAAABXAvmHAAABAUlEQVR4nO3XwRGDMAxEUYpIOakp/Q8Xp4HE2tUuFh508C2x/sMMA8cY49h5lQc0oDqgAa6NXp/3YNctAJlwJ6Q03AGxxp/nCS8XYnm4GyLFo4FZiA2AxjP3uwtBA9RwFiIDooGOp0+0ZxqwIl5FpG8dZzwygwbMNr8iHpmTBqyKj+bBgKqrnzmF21199hQa0IAGgICV8bPZzz2BBjTgqYAKhPwuVH0K8tto5SnYvgdmp7DFF1l0Clt8E69CZOMhQHQrqYhov6iNBrgg6P8tAAbxKwr9HRtPAf4h0EAmHI2nAU6IGi4BZghlZTrSACdEmS8DFIhjrg1QtcoDGlAdoK4vxH0t2pOWAbAAAAAASUVORK5CYII='),(81,'sleeve','text','STORM',NULL),(84,'front_center','text','SUMMER 27',NULL),(85,'back_center','logo',NULL,'data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAADAAAAAwCAYAAABXAvmHAAABAUlEQVR4nO3XwRGDMAxEUQpLiakphXFxGkisXe1i4UEH3xLrP8wwcIwxjp1XeUADqgMa4Nro834Ndt0CkAl3QkrDHRBr/Hme8HIhloe7IVI8GpiF2ABoPHO/uxA0QA1nITIgGuh4+kR7pgEr4lVE+tZxxiMzaMBs8yvikTlpwKr4aB4MqLr6mVO43dVnT6EBDWgACFgZP5v93BNoQAOeCqhAyO9C1acgv41WnoLte2B2Clt8kUWnsMU38SpENh4CRLeSioj2i9pogAuC/t8CYBC/otDfsfEU4B8CDWTC0Xga4ISo4RJghlBWpiMNcEKU+TJAgTjm2gBVqzygAdUB6voCFaEjD/01VMUAAAAASUVORK5CYII='),(87,'left_chest','logo',NULL,'data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAADAAAAAwCAYAAABXAvmHAAAA/klEQVR4nO3XQRKDMAxDUU6S+5+RTXqBNpYsNSaDF9m18X+EYeCac14nr/KABlQHNMC10RhjsusRgEy4E1Ia7oBY4+/7hpcLsT3cDZHi0cAsxAZA45n73YWgAWo4C5EB0UDH0yfaMw3YEa8i0reOMx6ZQQNWm/8jHpmTBuyKj+bBgKqrnzmFx1199hQa0IAGgICd8avZ7z2BBjTgrYAKhPwuVH0K8tto5SnYvgdWp3DEF1l0Ckd8E+9CZOMhQHQrqYhov6iNBrgg6P8tAAbxLQr9HRtPAX4h0EAmHI2nAU6IGi4BVghlZTrSACdEmS8DFIhjrg1QtcoDGlAdoK4P9S6zOAxqUEUAAAAASUVORK5CYII=');
/*!40000 ALTER TABLE `inquiry_prints` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `inquiry_sizes`
--

DROP TABLE IF EXISTS `inquiry_sizes`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `inquiry_sizes` (
  `inquiry_id` bigint NOT NULL,
  `size` varchar(5) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `quantity` int NOT NULL,
  PRIMARY KEY (`inquiry_id`,`size`),
  CONSTRAINT `inquiry_sizes_ibfk_1` FOREIGN KEY (`inquiry_id`) REFERENCES `inquiries` (`inquiry_id`) ON DELETE CASCADE,
  CONSTRAINT `inquiry_sizes_chk_1` CHECK ((`quantity` > 0))
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `inquiry_sizes`
--

LOCK TABLES `inquiry_sizes` WRITE;
/*!40000 ALTER TABLE `inquiry_sizes` DISABLE KEYS */;
INSERT INTO `inquiry_sizes` VALUES (68,'L',100),(68,'M',100),(68,'XL',100),(69,'L',100),(69,'M',100),(70,'2XL',30),(70,'L',120),(70,'M',120),(70,'S',60),(70,'XL',70),(71,'2XL',20),(71,'L',90),(71,'M',90),(71,'S',40),(71,'XL',50),(72,'2XL',20),(72,'L',70),(72,'M',70),(72,'S',30),(72,'XL',40),(73,'2XL',20),(73,'L',80),(73,'M',80),(73,'S',40),(73,'XL',40),(74,'2XL',10),(74,'L',40),(74,'M',40),(74,'S',20),(74,'XL',30),(75,'30',30),(75,'32',70),(75,'34',70),(75,'36',40),(75,'38',20),(76,'2XL',20),(76,'L',80),(76,'M',80),(76,'S',40),(76,'XL',40),(77,'2XL',20),(77,'L',90),(77,'M',90),(77,'S',40),(77,'XL',50),(78,'30',30),(78,'32',50),(78,'34',50),(78,'36',30),(78,'38',10),(79,'2XL',20),(79,'L',60),(79,'M',60),(79,'S',30),(79,'XL',30),(80,'2XL',10),(80,'L',50),(80,'M',50),(80,'S',20),(80,'XL',30),(81,'2XL',10),(81,'L',40),(81,'M',40),(81,'S',20),(81,'XL',20),(82,'2XL',10),(82,'L',50),(82,'M',50),(82,'S',20),(82,'XL',30),(83,'30',30),(83,'32',60),(83,'34',60),(83,'36',30),(83,'38',20),(84,'2XL',40),(84,'L',150),(84,'M',150),(84,'S',80),(84,'XL',80),(85,'2XL',10),(85,'L',40),(85,'M',40),(85,'S',20),(85,'XL',30),(86,'2XL',10),(86,'L',40),(86,'M',40),(86,'S',20),(86,'XL',20),(87,'2XL',20),(87,'L',70),(87,'M',70),(87,'S',40),(87,'XL',40),(88,'2XL',20),(88,'L',90),(88,'M',90),(88,'S',40),(88,'XL',50),(89,'L',20),(89,'M',20),(89,'S',10),(89,'XL',10);
/*!40000 ALTER TABLE `inquiry_sizes` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `inspections`
--

DROP TABLE IF EXISTS `inspections`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `inspections` (
  `inspection_id` bigint NOT NULL AUTO_INCREMENT,
  `batch_id` bigint NOT NULL,
  `inspector_id` bigint NOT NULL,
  `inspected_on` date NOT NULL,
  `aql_level` varchar(20) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `sample_size` int NOT NULL,
  PRIMARY KEY (`inspection_id`),
  KEY `batch_id` (`batch_id`),
  KEY `inspector_id` (`inspector_id`),
  CONSTRAINT `inspections_ibfk_1` FOREIGN KEY (`batch_id`) REFERENCES `batches` (`batch_id`),
  CONSTRAINT `inspections_ibfk_2` FOREIGN KEY (`inspector_id`) REFERENCES `users` (`user_id`),
  CONSTRAINT `inspections_chk_1` CHECK ((`sample_size` > 0))
) ENGINE=InnoDB AUTO_INCREMENT=55 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `inspections`
--

LOCK TABLES `inspections` WRITE;
/*!40000 ALTER TABLE `inspections` DISABLE KEYS */;
INSERT INTO `inspections` VALUES (33,33,89,'2026-11-28','100%',300),(34,34,89,'2026-10-10','100%',212),(35,35,89,'2026-10-12','100%',212),(36,36,89,'2026-10-13','100%',3),(37,37,89,'2026-10-18','100%',155),(38,38,89,'2026-10-20','100%',155),(39,39,89,'2026-10-21','100%',5),(40,40,89,'2026-10-22','100%',125),(41,41,89,'2026-10-24','100%',125),(42,42,89,'2026-10-25','100%',5),(43,43,89,'2026-11-01','100%',140),(44,44,89,'2026-11-03','100%',140),(45,45,89,'2026-11-04','100%',5),(46,46,89,'2026-11-13','100%',80),(47,47,89,'2026-11-15','100%',80),(48,48,89,'2026-11-16','100%',5),(49,49,89,'2026-11-18','100%',125),(50,50,89,'2026-11-20','100%',125),(51,51,89,'2026-11-21','100%',5),(52,52,89,'2026-11-24','100%',63),(53,53,89,'2026-11-26','100%',63),(54,54,89,'2026-12-05','100%',50);
/*!40000 ALTER TABLE `inspections` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `invoices`
--

DROP TABLE IF EXISTS `invoices`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `invoices` (
  `invoice_id` bigint NOT NULL AUTO_INCREMENT,
  `shipment_id` bigint DEFAULT NULL,
  `local_order_id` bigint DEFAULT NULL,
  `invoice_no` varchar(60) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `market` enum('EXPORT','LOCAL') CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `currency` enum('USD','BDT') CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `amount` decimal(14,2) NOT NULL,
  `status` enum('Draft','Issued','Paid','Void') CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL DEFAULT 'Draft',
  `due_date` date DEFAULT NULL,
  `issued_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  `created_by` bigint DEFAULT NULL,
  PRIMARY KEY (`invoice_id`),
  UNIQUE KEY `invoice_no` (`invoice_no`),
  UNIQUE KEY `shipment_id` (`shipment_id`),
  KEY `local_order_id` (`local_order_id`),
  KEY `created_by` (`created_by`),
  CONSTRAINT `invoices_ibfk_1` FOREIGN KEY (`shipment_id`) REFERENCES `shipments` (`shipment_id`),
  CONSTRAINT `invoices_ibfk_2` FOREIGN KEY (`local_order_id`) REFERENCES `local_orders` (`local_order_id`),
  CONSTRAINT `invoices_ibfk_3` FOREIGN KEY (`created_by`) REFERENCES `users` (`user_id`),
  CONSTRAINT `invoices_chk_1` CHECK ((`amount` >= 0)),
  CONSTRAINT `invoices_market_chk` CHECK ((((`market` = _utf8mb4'EXPORT') and (`shipment_id` is not null) and (`local_order_id` is null)) or ((`market` = _utf8mb4'LOCAL') and (`currency` = _utf8mb4'BDT') and (`local_order_id` is not null) and (`shipment_id` is null))))
) ENGINE=InnoDB AUTO_INCREMENT=14 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `invoices`
--

LOCK TABLES `invoices` WRITE;
/*!40000 ALTER TABLE `invoices` DISABLE KEYS */;
INSERT INTO `invoices` VALUES (1,1,NULL,'INV-0001','EXPORT','BDT',111952.50,'Paid','2026-12-28','2026-11-27 18:00:00',87),(2,NULL,1,'SINV-0001','LOCAL','BDT',822.74,'Paid',NULL,'2026-11-27 18:35:16',NULL),(3,2,NULL,'INV-0003','EXPORT','BDT',98390.16,'Paid','2026-11-14','2026-10-14 18:00:00',87),(4,3,NULL,'INV-0004','EXPORT','BDT',122102.55,'Paid','2026-11-22','2026-10-22 18:00:00',87),(5,4,NULL,'INV-0005','EXPORT','BDT',106854.48,'Issued','2026-11-26','2026-10-26 18:00:00',87),(6,5,NULL,'INV-0006','EXPORT','BDT',230971.00,'Issued','2026-12-06','2026-11-05 18:00:00',87),(7,NULL,2,'SINV-0002','LOCAL','BDT',1530.38,'Paid',NULL,'2026-12-01 19:44:30',NULL),(8,NULL,3,'SINV-0003','LOCAL','BDT',2134.45,'Paid',NULL,'2026-12-01 19:44:32',NULL),(9,NULL,4,'SINV-0004','LOCAL','BDT',233.19,'Paid',NULL,'2026-12-01 19:44:32',NULL),(10,NULL,5,'SINV-0005','LOCAL','BDT',449.30,'Paid',NULL,'2026-12-01 19:44:33',NULL),(11,NULL,7,'SINV-0007','LOCAL','BDT',1202.43,'Paid',NULL,'2026-12-01 19:44:35',NULL),(12,NULL,8,'SINV-0008','LOCAL','BDT',497.36,'Paid',NULL,'2026-12-01 19:44:36',NULL),(13,NULL,9,'SINV-0009','LOCAL','BDT',497.36,'Paid',NULL,'2026-12-01 19:44:36',NULL);
/*!40000 ALTER TABLE `invoices` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `item_defects`
--

DROP TABLE IF EXISTS `item_defects`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `item_defects` (
  `item_id` bigint NOT NULL,
  `defect_type_id` bigint NOT NULL,
  `remarks` varchar(255) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  PRIMARY KEY (`item_id`,`defect_type_id`),
  KEY `defect_type_id` (`defect_type_id`),
  CONSTRAINT `item_defects_ibfk_1` FOREIGN KEY (`item_id`) REFERENCES `graded_items` (`item_id`) ON DELETE CASCADE,
  CONSTRAINT `item_defects_ibfk_2` FOREIGN KEY (`defect_type_id`) REFERENCES `defect_types` (`defect_type_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `item_defects`
--

LOCK TABLES `item_defects` WRITE;
/*!40000 ALTER TABLE `item_defects` DISABLE KEYS */;
INSERT INTO `item_defects` VALUES (2966,1,NULL),(2967,1,NULL),(2968,8,NULL),(2969,8,NULL),(2970,8,NULL),(3266,3,NULL),(3267,4,NULL),(3268,4,NULL),(3269,7,NULL),(3270,7,NULL),(3271,7,NULL),(3272,2,NULL),(3273,2,NULL),(3274,5,NULL),(3275,5,NULL),(3276,5,NULL),(3277,5,NULL),(3278,5,NULL),(3279,5,NULL),(3280,2,NULL),(3478,4,NULL),(3479,4,NULL),(3480,4,NULL),(3481,4,NULL),(3482,8,NULL),(3483,7,NULL),(3484,7,NULL),(3485,7,NULL),(3486,2,NULL),(3487,2,NULL),(3488,2,NULL),(3489,1,NULL),(3490,1,NULL),(3491,1,NULL),(3492,5,NULL),(3693,7,NULL),(3694,7,NULL),(3695,7,NULL),(3696,3,NULL),(3697,3,NULL),(3698,3,NULL),(3699,1,NULL),(3700,1,NULL),(3701,1,NULL),(3702,7,NULL),(3703,7,NULL),(3704,3,NULL),(3705,3,NULL),(3848,5,NULL),(3849,5,NULL),(3850,5,NULL),(3851,7,NULL),(3852,5,NULL),(3853,5,NULL),(3854,4,NULL),(3855,2,NULL),(3856,2,NULL),(3857,2,NULL),(3858,3,NULL),(3859,3,NULL),(3860,3,NULL),(3861,1,NULL),(3862,1,NULL),(3863,1,NULL),(4008,7,NULL),(4009,7,NULL),(4010,7,NULL),(4011,4,NULL),(4012,5,NULL),(4013,5,NULL),(4014,3,NULL),(4015,3,NULL),(4016,3,NULL),(4133,5,NULL),(4134,4,NULL),(4135,2,NULL),(4136,2,NULL),(4137,2,NULL),(4138,4,NULL),(4139,4,NULL),(4140,4,NULL),(4141,5,NULL),(4142,5,NULL),(4143,5,NULL),(4263,2,NULL),(4264,2,NULL),(4265,2,NULL),(4266,5,NULL),(4267,5,NULL),(4268,5,NULL),(4269,7,NULL),(4270,7,NULL),(4403,7,NULL),(4404,7,NULL),(4548,4,NULL),(4549,4,NULL),(4550,4,NULL),(4551,3,NULL),(4552,3,NULL),(4553,4,NULL),(4554,2,NULL),(4555,7,NULL),(4556,7,NULL),(4557,7,NULL),(4558,7,NULL),(4559,3,NULL),(4628,2,NULL),(4713,8,NULL),(4714,8,NULL),(4715,5,NULL),(4716,5,NULL),(4717,4,NULL),(4718,8,NULL),(4838,2,NULL),(4839,4,NULL),(4840,5,NULL),(4841,5,NULL),(4842,5,NULL),(4843,1,NULL),(4968,8,NULL),(4969,8,NULL),(4970,8,NULL),(4971,8,NULL),(4972,3,NULL),(4973,3,NULL),(4974,4,NULL),(4975,4,NULL),(5031,3,NULL),(5032,3,NULL),(5033,3,NULL),(5034,1,NULL),(5035,1,NULL),(5036,1,NULL),(5037,7,NULL),(5038,7,NULL),(5039,7,NULL),(5094,1,NULL),(5095,1,NULL),(5096,1,NULL);
/*!40000 ALTER TABLE `item_defects` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `local_order_items`
--

DROP TABLE IF EXISTS `local_order_items`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `local_order_items` (
  `local_item_id` bigint NOT NULL AUTO_INCREMENT,
  `local_order_id` bigint NOT NULL,
  `item_id` bigint NOT NULL,
  `unit_price` decimal(12,2) NOT NULL,
  `is_active` tinyint(1) NOT NULL DEFAULT '1',
  `active_item_id` bigint GENERATED ALWAYS AS (if(`is_active`,`item_id`,NULL)) STORED,
  PRIMARY KEY (`local_item_id`),
  UNIQUE KEY `local_order_id` (`local_order_id`,`item_id`),
  UNIQUE KEY `active_item_id` (`active_item_id`),
  KEY `item_id` (`item_id`),
  CONSTRAINT `local_order_items_ibfk_1` FOREIGN KEY (`local_order_id`) REFERENCES `local_orders` (`local_order_id`) ON DELETE CASCADE,
  CONSTRAINT `local_order_items_ibfk_2` FOREIGN KEY (`item_id`) REFERENCES `graded_items` (`item_id`),
  CONSTRAINT `local_order_items_chk_1` CHECK ((`unit_price` >= 0))
) ENGINE=InnoDB AUTO_INCREMENT=35 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `local_order_items`
--

LOCK TABLES `local_order_items` WRITE;
/*!40000 ALTER TABLE `local_order_items` DISABLE KEYS */;
INSERT INTO `local_order_items` (`local_item_id`, `local_order_id`, `item_id`, `unit_price`, `is_active`) VALUES (6,1,2966,303.60,1),(7,1,2967,303.60,1),(8,2,2968,151.80,1),(9,2,2969,151.80,1),(10,2,4556,666.01,1),(11,2,4968,295.86,1),(12,3,4012,281.20,1),(13,3,4013,281.20,1),(14,3,4713,235.22,1),(15,3,4714,235.22,1),(16,3,4974,443.79,1),(17,3,4975,443.79,1),(18,4,2970,151.80,1),(19,5,4839,352.84,1),(20,6,4263,710.68,0),(21,6,4264,710.68,0),(22,6,4265,710.68,0),(23,6,4548,666.01,0),(24,6,4551,888.02,0),(25,7,3704,342.74,1),(26,7,4263,710.68,1),(27,8,3280,198.77,1),(28,8,3489,198.77,1),(29,9,3272,198.77,1),(30,9,3273,198.77,1),(31,10,3696,342.74,1),(32,10,4551,888.02,1),(33,10,4552,888.02,1),(34,10,4628,888.02,1);
/*!40000 ALTER TABLE `local_order_items` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `local_orders`
--

DROP TABLE IF EXISTS `local_orders`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `local_orders` (
  `local_order_id` bigint NOT NULL AUTO_INCREMENT,
  `customer_id` bigint NOT NULL,
  `recipient_name` varchar(120) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `phone` varchar(30) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `order_date` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  `shipping_address` text CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `district` varchar(60) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `delivery_type` enum('Standard','Express') CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL DEFAULT 'Standard',
  `subtotal` decimal(12,2) NOT NULL DEFAULT '0.00',
  `vat` decimal(12,2) NOT NULL DEFAULT '0.00',
  `delivery_charge` decimal(12,2) NOT NULL DEFAULT '0.00',
  `express_fee` decimal(12,2) NOT NULL DEFAULT '0.00',
  `payment_method_id` int DEFAULT NULL,
  `total` decimal(12,2) NOT NULL DEFAULT '0.00',
  `status` enum('Pending','Paid','Completed','Cancelled') CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL DEFAULT 'Pending',
  `delivery_status` enum('Pending','Dispatched','In Transit','Delivered') CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL DEFAULT 'Pending',
  `courier` varchar(60) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `dispatched_at` datetime DEFAULT NULL,
  `tracking_code` varchar(80) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `delivered_at` datetime DEFAULT NULL,
  `cancelled_at` datetime DEFAULT NULL,
  `cancel_reason` varchar(255) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `updated_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
  PRIMARY KEY (`local_order_id`),
  UNIQUE KEY `tracking_code` (`tracking_code`),
  KEY `idx_local_orders_customer` (`customer_id`,`status`),
  KEY `payment_method_id` (`payment_method_id`),
  CONSTRAINT `local_orders_ibfk_1` FOREIGN KEY (`customer_id`) REFERENCES `customers` (`customer_id`),
  CONSTRAINT `local_orders_ibfk_2` FOREIGN KEY (`payment_method_id`) REFERENCES `payment_methods` (`method_id`),
  CONSTRAINT `local_orders_chk_1` CHECK (((`subtotal` >= 0) and (`vat` >= 0) and (`delivery_charge` >= 0) and (`express_fee` >= 0))),
  CONSTRAINT `local_orders_chk_2` CHECK ((`total` = (((`subtotal` + `vat`) + `delivery_charge`) + `express_fee`))),
  CONSTRAINT `local_orders_chk_3` CHECK (((`delivery_type` = _utf8mb4'Express') or (`express_fee` = 0)))
) ENGINE=InnoDB AUTO_INCREMENT=11 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `local_orders`
--

LOCK TABLES `local_orders` WRITE;
/*!40000 ALTER TABLE `local_orders` DISABLE KEYS */;
INSERT INTO `local_orders` VALUES (1,28,'Customer Imty','01700000000','2026-11-27 18:32:03','House 1, Road 1, Dhaka, Bangladesh','Dhaka','Express',607.20,45.54,70.00,100.00,4,822.74,'Completed','Delivered','Pathao Courier','2026-11-28 00:33:39','Ak-47','2026-11-28 00:35:16',NULL,NULL,'2026-11-27 18:35:16'),(2,28,'Customer Imty','01700000000','2026-11-19 05:59:00','House 1, Road 1, Dhaka, Bangladesh','Dhaka','Express',1265.47,94.91,70.00,100.00,1,1530.38,'Completed','Delivered','Pathao Courier','2026-11-20 12:15:00','GOMS-SO0002-Q47T','2026-11-21 13:22:00',NULL,NULL,'2026-12-01 19:44:31'),(3,28,'Customer Imty','01700000000','2026-11-21 05:52:00','House 1, Road 1, Dhaka, Bangladesh','Dhaka','Standard',1920.42,144.03,70.00,0.00,4,2134.45,'Completed','Delivered','Steadfast Courier','2026-11-22 12:11:00','GOMS-SO0003-S9L4','2026-11-23 13:14:00',NULL,NULL,'2026-12-01 19:44:32'),(4,28,'Customer Imty','01700000000','2026-11-23 05:17:00','House 1, Road 1, Dhaka, Bangladesh','Dhaka','Standard',151.80,11.39,70.00,0.00,2,233.19,'Completed','Delivered','RedX','2026-11-24 12:29:00','GOMS-SO0004-J85C','2026-11-25 13:05:00',NULL,NULL,'2026-12-01 19:44:33'),(5,28,'Customer Imty','01700000000','2026-11-25 05:42:00','House 1, Road 1, Dhaka, Bangladesh','Dhaka','Standard',352.84,26.46,70.00,0.00,1,449.30,'Completed','Delivered','Pathao Courier','2026-11-26 12:09:00','GOMS-SO0005-VGVM','2026-11-27 13:32:00',NULL,NULL,'2026-12-01 19:44:34'),(6,28,'Customer Imty','01700000000','2026-11-27 05:43:00','House 1, Road 1, Dhaka, Bangladesh','Dhaka','Express',3686.07,276.46,70.00,100.00,4,4132.53,'Cancelled','Pending',NULL,NULL,NULL,NULL,'2026-11-27 15:05:00',NULL,'2026-12-01 19:44:34'),(7,28,'Customer Imty','01700000000','2026-11-28 05:35:00','House 1, Road 1, Dhaka, Bangladesh','Dhaka','Standard',1053.42,79.01,70.00,0.00,1,1202.43,'Paid','In Transit','Sundarban Courier','2026-11-29 12:19:00','GOMS-SO0007-SUFU',NULL,NULL,NULL,'2026-12-01 19:44:35'),(8,28,'Customer Imty','01700000000','2026-11-30 05:26:00','House 1, Road 1, Dhaka, Bangladesh','Dhaka','Standard',397.54,29.82,70.00,0.00,2,497.36,'Paid','Dispatched','RedX','2026-12-01 12:55:00','GOMS-SO0008-K5M4',NULL,NULL,NULL,'2026-12-01 19:44:36'),(9,28,'Customer Imty','01700000000','2026-12-01 05:13:00','House 1, Road 1, Dhaka, Bangladesh','Dhaka','Standard',397.54,29.82,70.00,0.00,1,497.36,'Paid','Pending',NULL,NULL,NULL,NULL,NULL,NULL,'2026-12-01 19:44:36'),(10,28,'Customer Imty','01700000000','2026-12-01 19:39:37','House 1, Road 1, Dhaka, Bangladesh','Dhaka','Standard',3006.80,225.51,70.00,0.00,4,3302.31,'Pending','Pending',NULL,NULL,NULL,NULL,NULL,NULL,'2026-12-01 19:39:37');
/*!40000 ALTER TABLE `local_orders` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `materials`
--

DROP TABLE IF EXISTS `materials`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `materials` (
  `material_id` bigint NOT NULL AUTO_INCREMENT,
  `supplier_id` bigint DEFAULT NULL,
  `name` varchar(160) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `category` enum('Fabric','Trim','Packaging','Other') CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL DEFAULT 'Fabric',
  `unit` varchar(20) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `unit_price` decimal(12,2) NOT NULL DEFAULT '0.00',
  `is_active` tinyint(1) NOT NULL DEFAULT '1',
  PRIMARY KEY (`material_id`),
  KEY `supplier_id` (`supplier_id`),
  CONSTRAINT `materials_ibfk_1` FOREIGN KEY (`supplier_id`) REFERENCES `suppliers` (`supplier_id`),
  CONSTRAINT `materials_chk_1` CHECK ((`unit_price` >= 0))
) ENGINE=InnoDB AUTO_INCREMENT=24 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `materials`
--

LOCK TABLES `materials` WRITE;
/*!40000 ALTER TABLE `materials` DISABLE KEYS */;
INSERT INTO `materials` VALUES (1,1,'Single jersey cotton 160 GSM','Fabric','kg',520.00,1),(2,1,'Pique cotton 200 GSM','Fabric','kg',580.00,1),(3,1,'Fleece 280 GSM','Fabric','kg',640.00,1),(4,1,'1x1 Rib 220 GSM','Fabric','kg',560.00,1),(5,2,'Cotton twill 240 GSM','Fabric','m',260.00,1),(6,2,'Poplin 120 GSM','Fabric','m',180.00,1),(7,3,'Sewing thread (5000 m cone)','Trim','cone',95.00,1),(8,3,'Shirt button, 4-hole','Trim','pcs',0.80,1),(9,3,'Metal zipper 18 cm','Trim','pcs',12.00,1),(10,3,'Main woven label','Trim','pcs',1.50,1),(11,3,'Care label','Trim','pcs',0.60,1),(12,3,'Hang tag','Trim','pcs',1.20,1),(13,4,'Polybag','Packaging','pcs',2.50,1),(14,4,'Export carton, 5-ply','Packaging','pcs',85.00,1);
/*!40000 ALTER TABLE `materials` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `notifications`
--

DROP TABLE IF EXISTS `notifications`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `notifications` (
  `notification_id` bigint NOT NULL AUTO_INCREMENT,
  `user_id` bigint NOT NULL,
  `po_id` bigint DEFAULT NULL,
  `event_type` enum('STAGE_CHANGE','DEADLINE_MISSED','GRADE_ASSIGNED','LOW_STOCK','ORDER_STATUS','GENERAL','INQUIRY','QUOTATION','SAMPLE','MATERIALS','INVOICE','PAYMENT','SHOP_ORDER') CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL DEFAULT 'GENERAL',
  `title` varchar(120) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL DEFAULT '',
  `message` varchar(500) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `link` varchar(255) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `is_read` tinyint(1) NOT NULL DEFAULT '0',
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`notification_id`),
  KEY `po_id` (`po_id`),
  KEY `idx_notif_user` (`user_id`,`is_read`),
  KEY `idx_notifications_user` (`user_id`,`is_read`,`created_at`),
  CONSTRAINT `notifications_ibfk_1` FOREIGN KEY (`user_id`) REFERENCES `users` (`user_id`) ON DELETE CASCADE,
  CONSTRAINT `notifications_ibfk_2` FOREIGN KEY (`po_id`) REFERENCES `purchase_orders` (`po_id`) ON DELETE SET NULL
) ENGINE=InnoDB AUTO_INCREMENT=255 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `notifications`
--

LOCK TABLES `notifications` WRITE;
/*!40000 ALTER TABLE `notifications` DISABLE KEYS */;
INSERT INTO `notifications` VALUES (1,87,NULL,'INQUIRY','New inquiry','Buyer Niloy sent \"Plain Polo Charcoal\" for a quotation.','/merchandiser/inquiries.html#68',1,'2026-11-27 17:33:55'),(2,86,NULL,'QUOTATION','Quotation received','Your quotation for \"Plain Polo Charcoal\" is ready: BDT 379.50 per piece, valid until 11 Dec 2026. Accept it to place the order.','/buyer/quotations.html',1,'2026-11-27 17:39:25'),(3,87,42,'QUOTATION','Quotation accepted','Buyer Niloy accepted the quotation for \"Plain Polo Charcoal\". Order PO-2026-0068 is confirmed.','/merchandiser/orders.html#42',1,'2026-11-27 17:42:43'),(4,86,42,'ORDER_STATUS','Order PO-2026-0068: Sampling','Your order PO-2026-0068 (Plain Polo Charcoal) is in sampling: we are making your sample.','/buyer/orders.html#42',1,'2026-11-27 17:44:06'),(5,86,42,'SAMPLE','Sample to review','We sent you the Pre-production sample for order PO-2026-0068 (Plain Polo Charcoal). Please approve it or ask for changes.','/buyer/orders.html#42',1,'2026-11-27 17:49:41'),(6,87,42,'SAMPLE','Sample approved','Buyer Niloy approved the Pre-production sample of PO-2026-0068: \"All Ok, start the production.\"','/merchandiser/samples.html#14',1,'2026-11-27 17:50:58'),(7,86,42,'ORDER_STATUS','Order PO-2026-0068: In Production','Your order PO-2026-0068 (Plain Polo Charcoal) is in production: cutting and sewing have started.','/buyer/orders.html#42',1,'2026-11-27 17:51:58'),(8,90,42,'ORDER_STATUS','Order in production','PO-2026-0068 (Plain Polo Charcoal, 300 pcs) moved to production. Plan it on a line.','/production/orders.html#42',1,'2026-11-27 17:51:58'),(9,94,42,'MATERIALS','Materials list for PO-2026-0068','The merchandiser saved the materials for PO-2026-0068 (Plain Polo Charcoal, 300 pcs): 1 materials to issue.','/store/issues.html#42',1,'2026-11-27 18:00:45'),(10,94,42,'MATERIALS','Materials list for PO-2026-0068','The merchandiser saved the materials for PO-2026-0068 (Plain Polo Charcoal, 300 pcs): 1 materials to issue.','/store/issues.html#42',1,'2026-11-27 18:00:56'),(11,94,42,'MATERIALS','Materials list for PO-2026-0068','The merchandiser saved the materials for PO-2026-0068 (Plain Polo Charcoal, 300 pcs): 1 materials to issue.','/store/issues.html#42',1,'2026-11-27 18:01:40'),(12,90,42,'MATERIALS','Materials issued: PO-2026-0068','The store issued every material for PO-2026-0068 (Plain Polo Charcoal). Cutting can start.','/production/orders.html#42',1,'2026-11-27 18:02:18'),(13,89,42,'STAGE_CHANGE','Pieces ready for inspection','300 finished pieces of PO-2026-0068 (Plain Polo Charcoal) are waiting for grading.','/grading/inspections.html#42',1,'2026-11-27 18:05:56'),(14,87,42,'GRADE_ASSIGNED','Quality check finished: PO-2026-0068','All 300 pieces of PO-2026-0068 (Plain Polo Charcoal) are graded. Mark the order inspected, then pack and ship it.','/merchandiser/orders.html#42',1,'2026-11-27 18:08:25'),(15,86,42,'ORDER_STATUS','Order PO-2026-0068: Inspected','Your order PO-2026-0068 (Plain Polo Charcoal) passed quality inspection and will be packed for shipping.','/buyer/orders.html#42',1,'2026-11-27 18:10:36'),(16,86,42,'ORDER_STATUS','Order PO-2026-0068 shipped','Your order PO-2026-0068 (Plain Polo Charcoal) left the factory: 295 pcs in 15 cartons by Road with Ratul\'s Truck, BL Ak-47. Invoice INV-0001 is issued.','/buyer/orders.html#42',1,'2026-11-27 18:20:21'),(17,87,42,'PAYMENT','Buyer payment to confirm','Buyer Niloy sent BDT 111,952.50 for INV-0001 (ref TT-20261128-939165). Check the bank, then confirm it.','/merchandiser/invoices.html#1',1,'2026-11-27 18:23:21'),(18,86,42,'PAYMENT','Payment confirmed','Your payment of BDT 111,952.50 for INV-0001 reached our bank. The invoice is paid in full.','/buyer/orders.html#42',1,'2026-11-27 18:26:22'),(19,86,42,'ORDER_STATUS','Order PO-2026-0068 delivered','Your order PO-2026-0068 (Plain Polo Charcoal) was delivered on 28 Nov 2026. Thank you for working with us.','/buyer/orders.html#42',1,'2026-11-27 18:29:38'),(20,94,NULL,'SHOP_ORDER','New shop order SO-0001','SO-0001: 2 pieces to Dhaka, cash on delivery, EXPRESS. Pack and dispatch it.','/store/shop-orders.html#1',1,'2026-11-27 18:32:04'),(21,107,NULL,'SHOP_ORDER','Your order SO-0001 is on its way','We handed SO-0001 to Pathao Courier. Tracking code: Ak-47. Please keep the cash ready for the courier.','/shop/orders.html#1',1,'2026-11-27 18:33:39'),(22,107,NULL,'SHOP_ORDER','Order SO-0001 delivered','Your order SO-0001 was delivered and paid in cash. Thank you for shopping with us.','/shop/orders.html#1',1,'2026-11-27 18:35:16'),(23,1,NULL,'GENERAL','Staff account to approve','Ratul Hassan Niloy registered as QC Inspector. Check the account and approve it.','/admin/users.html#123',1,'2026-12-01 18:16:01'),(24,123,NULL,'GENERAL','Your account is approved','Welcome to GarmentsOMS, Ratul Hassan Niloy. The admin approved your QC Inspector account: you can log in now.','/auth/login.html',0,'2026-12-01 18:17:41'),(25,87,NULL,'INQUIRY','New inquiry','Buyer Niloy sent \"Demo100\" for a quotation.','/merchandiser/inquiries.html#69',1,'2026-12-01 18:39:02'),(26,86,NULL,'QUOTATION','Quotation received','Your quotation for \"Demo100\" is ready: BDT 753.83 per piece. It is valid for 24 hours (until 3 Dec 2026, 00:58). Accept it to place the order.','/buyer/quotations.html',0,'2026-12-01 18:58:02'),(27,87,NULL,'INQUIRY','New inquiry','Buyer Niloy sent \"Classic Crew Tee\" for a quotation.','/merchandiser/inquiries.html#70',1,'2026-09-27 09:50:00'),(28,86,NULL,'QUOTATION','Quotation received','Your quotation for \"Classic Crew Tee\" is ready: BDT 248.46 per piece. It is valid for 24 hours (until 3 Dec 2026, 01:43). Accept it to place the order.','/buyer/quotations.html',1,'2026-09-28 03:24:00'),(29,87,43,'QUOTATION','Quotation accepted','Buyer Niloy accepted the quotation for \"Classic Crew Tee\". Order PO-2026-0070 is confirmed.','/merchandiser/orders.html#43',1,'2026-09-29 11:45:00'),(30,86,43,'ORDER_STATUS','Order PO-2026-0070: Sampling','Your order PO-2026-0070 (Classic Crew Tee) is in sampling: we are making your sample.','/buyer/orders.html#43',1,'2026-09-30 05:29:00'),(31,86,43,'SAMPLE','Sample to review','We sent you the Fit sample for order PO-2026-0070 (Classic Crew Tee), tracking DHL 7623551. Please approve it or ask for changes.','/buyer/orders.html#43',1,'2026-10-02 06:50:00'),(32,87,43,'SAMPLE','Sample approved','Buyer Niloy approved the Fit sample of PO-2026-0070: \"Fit and colour are fine. Go ahead.\"','/merchandiser/samples.html#15',1,'2026-10-04 11:48:00'),(33,86,43,'ORDER_STATUS','Order PO-2026-0070: In Production','Your order PO-2026-0070 (Classic Crew Tee) is in production: cutting and sewing have started.','/buyer/orders.html#43',1,'2026-10-05 04:37:00'),(34,90,43,'ORDER_STATUS','Order in production','PO-2026-0070 (Classic Crew Tee, 427 pcs to make, 27 of them spare) moved to production. Plan it on a line.','/production/orders.html#43',1,'2026-10-05 04:37:00'),(35,94,43,'MATERIALS','Materials list for PO-2026-0070','The merchandiser saved the materials for PO-2026-0070 (Classic Crew Tee, 427 pcs to make): 8 materials to issue.','/store/issues.html#43',1,'2026-10-05 05:40:00'),(36,90,43,'MATERIALS','Materials ready: PO-2026-0070','The store gave out every material for PO-2026-0070 (Classic Crew Tee). Cutting can start.','/production/orders.html#43',1,'2026-10-05 08:11:00'),(37,89,43,'STAGE_CHANGE','Pieces ready for inspection','142 finished pieces of PO-2026-0070 (Classic Crew Tee) are waiting for grading.','/grading/inspections.html#43',1,'2026-10-09 12:35:00'),(38,123,43,'STAGE_CHANGE','Pieces ready for inspection','142 finished pieces of PO-2026-0070 (Classic Crew Tee) are waiting for grading.','/grading/inspections.html#43',1,'2026-10-09 12:35:00'),(39,89,43,'STAGE_CHANGE','Pieces ready for inspection','142 finished pieces of PO-2026-0070 (Classic Crew Tee) are waiting for grading.','/grading/inspections.html#43',1,'2026-10-10 12:33:00'),(40,123,43,'STAGE_CHANGE','Pieces ready for inspection','142 finished pieces of PO-2026-0070 (Classic Crew Tee) are waiting for grading.','/grading/inspections.html#43',1,'2026-10-10 12:33:00'),(41,89,43,'STAGE_CHANGE','Pieces ready for inspection','143 finished pieces of PO-2026-0070 (Classic Crew Tee) are waiting for grading.','/grading/inspections.html#43',1,'2026-10-11 12:12:00'),(42,123,43,'STAGE_CHANGE','Pieces ready for inspection','143 finished pieces of PO-2026-0070 (Classic Crew Tee) are waiting for grading.','/grading/inspections.html#43',1,'2026-10-11 12:12:00'),(43,87,43,'GRADE_ASSIGNED','Quality check finished: PO-2026-0070','All 427 pieces of PO-2026-0070 (Classic Crew Tee) are graded. Mark the order inspected, then pack and ship it.','/merchandiser/orders.html#43',1,'2026-10-13 10:10:00'),(44,86,43,'ORDER_STATUS','Order PO-2026-0070: Inspected','Your order PO-2026-0070 (Classic Crew Tee) passed quality inspection and will be packed for shipping.','/buyer/orders.html#43',1,'2026-10-14 04:01:00'),(45,86,43,'ORDER_STATUS','Order PO-2026-0070 shipped','Your order PO-2026-0070 (Classic Crew Tee) left the factory: 396 pcs in 18 cartons by Sea with Maersk Line, BL MAER 944509. Invoice INV-0003 is issued.','/buyer/orders.html#43',1,'2026-10-15 09:23:00'),(46,87,43,'PAYMENT','Buyer payment to confirm','Buyer Niloy sent BDT 49,195.08 for INV-0003 from account •••• 9021 (ref TT-20261202-074192). Check the bank, then confirm it.','/merchandiser/invoices.html#3',1,'2026-10-22 11:52:00'),(47,86,43,'PAYMENT','Payment confirmed','Your payment of BDT 49,195.08 for INV-0003 reached our bank. Still to pay: BDT 49,195.08.','/buyer/orders.html#43',1,'2026-10-23 09:19:00'),(48,86,43,'ORDER_STATUS','Order PO-2026-0070 delivered','Your order PO-2026-0070 (Classic Crew Tee) was delivered on 27 Oct 2026. Thank you for working with us.','/buyer/orders.html#43',1,'2026-10-27 03:05:00'),(49,87,43,'PAYMENT','Buyer payment to confirm','Buyer Niloy sent BDT 49,195.08 for INV-0003 from account •••• 9021 (ref TT-20261202-815985). Check the bank, then confirm it.','/merchandiser/invoices.html#3',1,'2026-10-30 07:10:00'),(50,86,43,'PAYMENT','Payment confirmed','Your payment of BDT 49,195.08 for INV-0003 reached our bank. The invoice is paid in full.','/buyer/orders.html#43',1,'2026-10-31 11:05:00'),(51,87,NULL,'INQUIRY','New inquiry','Buyer Niloy sent \"Harbour Polo\" for a quotation.','/merchandiser/inquiries.html#71',1,'2026-10-05 11:09:00'),(52,86,NULL,'QUOTATION','Quotation received','Your quotation for \"Harbour Polo\" is ready: BDT 428.43 per piece. It is valid for 24 hours (until 3 Dec 2026, 01:43). Accept it to place the order.','/buyer/quotations.html',1,'2026-10-06 07:46:00'),(53,87,44,'QUOTATION','Quotation accepted','Buyer Niloy accepted the quotation for \"Harbour Polo\". Order PO-2026-0071 is confirmed.','/merchandiser/orders.html#44',1,'2026-10-07 03:02:00'),(54,86,44,'ORDER_STATUS','Order PO-2026-0071: Sampling','Your order PO-2026-0071 (Harbour Polo) is in sampling: we are making your sample.','/buyer/orders.html#44',1,'2026-10-08 04:35:00'),(55,86,44,'SAMPLE','Sample to review','We sent you the Fit sample for order PO-2026-0071 (Harbour Polo), tracking DHL 4854803. Please approve it or ask for changes.','/buyer/orders.html#44',1,'2026-10-10 04:58:00'),(56,87,44,'SAMPLE','Sample approved','Buyer Niloy approved the Fit sample of PO-2026-0071: \"Fit and colour are fine. Go ahead.\"','/merchandiser/samples.html#16',1,'2026-10-12 07:59:00'),(57,86,44,'ORDER_STATUS','Order PO-2026-0071: In Production','Your order PO-2026-0071 (Harbour Polo) is in production: cutting and sewing have started.','/buyer/orders.html#44',1,'2026-10-13 04:38:00'),(58,90,44,'ORDER_STATUS','Order in production','PO-2026-0071 (Harbour Polo, 315 pcs to make, 25 of them spare) moved to production. Plan it on a line.','/production/orders.html#44',1,'2026-10-13 04:38:00'),(59,94,44,'MATERIALS','Materials list for PO-2026-0071','The merchandiser saved the materials for PO-2026-0071 (Harbour Polo, 315 pcs to make): 9 materials to issue.','/store/issues.html#44',1,'2026-10-13 05:40:00'),(60,90,44,'MATERIALS','Materials ready: PO-2026-0071','The store gave out every material for PO-2026-0071 (Harbour Polo). Cutting can start.','/production/orders.html#44',1,'2026-10-13 08:16:00'),(61,89,44,'STAGE_CHANGE','Pieces ready for inspection','105 finished pieces of PO-2026-0071 (Harbour Polo) are waiting for grading.','/grading/inspections.html#44',1,'2026-10-17 12:43:00'),(62,123,44,'STAGE_CHANGE','Pieces ready for inspection','105 finished pieces of PO-2026-0071 (Harbour Polo) are waiting for grading.','/grading/inspections.html#44',1,'2026-10-17 12:43:00'),(63,89,44,'STAGE_CHANGE','Pieces ready for inspection','105 finished pieces of PO-2026-0071 (Harbour Polo) are waiting for grading.','/grading/inspections.html#44',1,'2026-10-18 12:50:00'),(64,123,44,'STAGE_CHANGE','Pieces ready for inspection','105 finished pieces of PO-2026-0071 (Harbour Polo) are waiting for grading.','/grading/inspections.html#44',1,'2026-10-18 12:50:00'),(65,89,44,'STAGE_CHANGE','Pieces ready for inspection','105 finished pieces of PO-2026-0071 (Harbour Polo) are waiting for grading.','/grading/inspections.html#44',1,'2026-10-19 12:46:00'),(66,123,44,'STAGE_CHANGE','Pieces ready for inspection','105 finished pieces of PO-2026-0071 (Harbour Polo) are waiting for grading.','/grading/inspections.html#44',1,'2026-10-19 12:46:00'),(67,87,44,'GRADE_ASSIGNED','Quality check finished: PO-2026-0071','All 315 pieces of PO-2026-0071 (Harbour Polo) are graded. Mark the order inspected, then pack and ship it.','/merchandiser/orders.html#44',1,'2026-10-21 10:14:00'),(68,86,44,'ORDER_STATUS','Order PO-2026-0071: Inspected','Your order PO-2026-0071 (Harbour Polo) passed quality inspection and will be packed for shipping.','/buyer/orders.html#44',1,'2026-10-22 04:56:00'),(69,86,44,'ORDER_STATUS','Order PO-2026-0071 shipped','Your order PO-2026-0071 (Harbour Polo) left the factory: 285 pcs in 14 cartons by Sea with MSC, BL MSC 912759. Invoice INV-0004 is issued.','/buyer/orders.html#44',1,'2026-10-23 04:48:00'),(70,87,44,'PAYMENT','Buyer payment to confirm','Buyer Niloy sent BDT 61,051.28 for INV-0004 from account •••• 9021 (ref TT-20261202-378882). Check the bank, then confirm it.','/merchandiser/invoices.html#4',1,'2026-10-30 10:24:00'),(71,86,44,'PAYMENT','Payment confirmed','Your payment of BDT 61,051.28 for INV-0004 reached our bank. Still to pay: BDT 61,051.27.','/buyer/orders.html#44',1,'2026-10-31 07:13:00'),(72,86,44,'ORDER_STATUS','Order PO-2026-0071 delivered','Your order PO-2026-0071 (Harbour Polo) was delivered on 4 Nov 2026. Thank you for working with us.','/buyer/orders.html#44',1,'2026-11-04 05:01:00'),(73,87,44,'PAYMENT','Buyer payment to confirm','Buyer Niloy sent BDT 61,051.27 for INV-0004 from account •••• 9021 (ref TT-20261202-108676). Check the bank, then confirm it.','/merchandiser/invoices.html#4',1,'2026-11-07 09:31:00'),(74,86,44,'PAYMENT','Payment confirmed','Your payment of BDT 61,051.27 for INV-0004 reached our bank. The invoice is paid in full.','/buyer/orders.html#44',1,'2026-11-08 09:46:00'),(75,87,NULL,'INQUIRY','New inquiry','Buyer Niloy sent \"Oxford Office Shirt\" for a quotation.','/merchandiser/inquiries.html#72',1,'2026-10-09 10:29:00'),(76,86,NULL,'QUOTATION','Quotation received','Your quotation for \"Oxford Office Shirt\" is ready: BDT 468.66 per piece. It is valid for 24 hours (until 3 Dec 2026, 01:43). Accept it to place the order.','/buyer/quotations.html',1,'2026-10-10 07:45:00'),(77,87,45,'QUOTATION','Quotation accepted','Buyer Niloy accepted the quotation for \"Oxford Office Shirt\". Order PO-2026-0072 is confirmed.','/merchandiser/orders.html#45',1,'2026-10-11 04:29:00'),(78,86,45,'ORDER_STATUS','Order PO-2026-0072: Sampling','Your order PO-2026-0072 (Oxford Office Shirt) is in sampling: we are making your sample.','/buyer/orders.html#45',1,'2026-10-12 11:11:00'),(79,86,45,'SAMPLE','Sample to review','We sent you the Fit sample for order PO-2026-0072 (Oxford Office Shirt), tracking DHL 5172361. Please approve it or ask for changes.','/buyer/orders.html#45',1,'2026-10-14 05:11:00'),(80,87,45,'SAMPLE','Sample approved','Buyer Niloy approved the Fit sample of PO-2026-0072: \"Fit and colour are fine. Go ahead.\"','/merchandiser/samples.html#17',1,'2026-10-16 05:34:00'),(81,86,45,'ORDER_STATUS','Order PO-2026-0072: In Production','Your order PO-2026-0072 (Oxford Office Shirt) is in production: cutting and sewing have started.','/buyer/orders.html#45',1,'2026-10-17 04:18:00'),(82,90,45,'ORDER_STATUS','Order in production','PO-2026-0072 (Oxford Office Shirt, 255 pcs to make, 25 of them spare) moved to production. Plan it on a line.','/production/orders.html#45',1,'2026-10-17 04:18:00'),(83,94,45,'MATERIALS','Materials list for PO-2026-0072','The merchandiser saved the materials for PO-2026-0072 (Oxford Office Shirt, 255 pcs to make): 8 materials to issue.','/store/issues.html#45',1,'2026-10-17 05:56:00'),(84,90,45,'MATERIALS','Materials ready: PO-2026-0072','The store gave out every material for PO-2026-0072 (Oxford Office Shirt). Cutting can start.','/production/orders.html#45',1,'2026-10-17 08:30:00'),(85,89,45,'STAGE_CHANGE','Pieces ready for inspection','85 finished pieces of PO-2026-0072 (Oxford Office Shirt) are waiting for grading.','/grading/inspections.html#45',1,'2026-10-21 12:07:00'),(86,123,45,'STAGE_CHANGE','Pieces ready for inspection','85 finished pieces of PO-2026-0072 (Oxford Office Shirt) are waiting for grading.','/grading/inspections.html#45',1,'2026-10-21 12:07:00'),(87,89,45,'STAGE_CHANGE','Pieces ready for inspection','85 finished pieces of PO-2026-0072 (Oxford Office Shirt) are waiting for grading.','/grading/inspections.html#45',1,'2026-10-22 12:38:00'),(88,123,45,'STAGE_CHANGE','Pieces ready for inspection','85 finished pieces of PO-2026-0072 (Oxford Office Shirt) are waiting for grading.','/grading/inspections.html#45',1,'2026-10-22 12:38:00'),(89,89,45,'STAGE_CHANGE','Pieces ready for inspection','85 finished pieces of PO-2026-0072 (Oxford Office Shirt) are waiting for grading.','/grading/inspections.html#45',1,'2026-10-23 12:38:00'),(90,123,45,'STAGE_CHANGE','Pieces ready for inspection','85 finished pieces of PO-2026-0072 (Oxford Office Shirt) are waiting for grading.','/grading/inspections.html#45',1,'2026-10-23 12:38:00'),(91,87,45,'GRADE_ASSIGNED','Quality check finished: PO-2026-0072','All 255 pieces of PO-2026-0072 (Oxford Office Shirt) are graded. Mark the order inspected, then pack and ship it.','/merchandiser/orders.html#45',1,'2026-10-25 10:06:00'),(92,86,45,'ORDER_STATUS','Order PO-2026-0072: Inspected','Your order PO-2026-0072 (Oxford Office Shirt) passed quality inspection and will be packed for shipping.','/buyer/orders.html#45',1,'2026-10-26 04:44:00'),(93,86,45,'ORDER_STATUS','Order PO-2026-0072 shipped','Your order PO-2026-0072 (Oxford Office Shirt) left the factory: 228 pcs in 11 cartons by Sea with MSC, BL MSC 818692. Invoice INV-0005 is issued.','/buyer/orders.html#45',1,'2026-10-27 08:46:00'),(94,87,NULL,'INQUIRY','New inquiry','Buyer Niloy sent \"Winter Fleece Hoodie\" for a quotation.','/merchandiser/inquiries.html#73',1,'2026-10-19 06:29:00'),(95,86,NULL,'QUOTATION','Quotation received','Your quotation for \"Winter Fleece Hoodie\" is ready: BDT 888.35 per piece. It is valid for 24 hours (until 3 Dec 2026, 01:44). Accept it to place the order.','/buyer/quotations.html',1,'2026-10-20 09:54:00'),(96,87,46,'QUOTATION','Quotation accepted','Buyer Niloy accepted the quotation for \"Winter Fleece Hoodie\". Order PO-2026-0073 is confirmed.','/merchandiser/orders.html#46',1,'2026-10-21 04:12:00'),(97,86,46,'ORDER_STATUS','Order PO-2026-0073: Sampling','Your order PO-2026-0073 (Winter Fleece Hoodie) is in sampling: we are making your sample.','/buyer/orders.html#46',1,'2026-10-22 05:38:00'),(98,86,46,'SAMPLE','Sample to review','We sent you the Fit sample for order PO-2026-0073 (Winter Fleece Hoodie), tracking DHL 3328145. Please approve it or ask for changes.','/buyer/orders.html#46',1,'2026-10-24 08:28:00'),(99,87,46,'SAMPLE','Sample approved','Buyer Niloy approved the Fit sample of PO-2026-0073: \"Fit and colour are fine. Go ahead.\"','/merchandiser/samples.html#18',1,'2026-10-26 05:16:00'),(100,86,46,'ORDER_STATUS','Order PO-2026-0073: In Production','Your order PO-2026-0073 (Winter Fleece Hoodie) is in production: cutting and sewing have started.','/buyer/orders.html#46',1,'2026-10-27 04:17:00'),(101,90,46,'ORDER_STATUS','Order in production','PO-2026-0073 (Winter Fleece Hoodie, 285 pcs to make, 25 of them spare) moved to production. Plan it on a line.','/production/orders.html#46',1,'2026-10-27 04:17:00'),(102,94,46,'MATERIALS','Materials list for PO-2026-0073','The merchandiser saved the materials for PO-2026-0073 (Winter Fleece Hoodie, 285 pcs to make): 8 materials to issue.','/store/issues.html#46',1,'2026-10-27 05:31:00'),(103,90,46,'MATERIALS','Materials ready: PO-2026-0073','The store gave out every material for PO-2026-0073 (Winter Fleece Hoodie). Cutting can start.','/production/orders.html#46',1,'2026-10-27 08:33:00'),(104,89,46,'STAGE_CHANGE','Pieces ready for inspection','95 finished pieces of PO-2026-0073 (Winter Fleece Hoodie) are waiting for grading.','/grading/inspections.html#46',1,'2026-10-31 12:43:00'),(105,123,46,'STAGE_CHANGE','Pieces ready for inspection','95 finished pieces of PO-2026-0073 (Winter Fleece Hoodie) are waiting for grading.','/grading/inspections.html#46',1,'2026-10-31 12:43:00'),(106,89,46,'STAGE_CHANGE','Pieces ready for inspection','95 finished pieces of PO-2026-0073 (Winter Fleece Hoodie) are waiting for grading.','/grading/inspections.html#46',1,'2026-11-01 12:03:00'),(107,123,46,'STAGE_CHANGE','Pieces ready for inspection','95 finished pieces of PO-2026-0073 (Winter Fleece Hoodie) are waiting for grading.','/grading/inspections.html#46',1,'2026-11-01 12:03:00'),(108,89,46,'STAGE_CHANGE','Pieces ready for inspection','95 finished pieces of PO-2026-0073 (Winter Fleece Hoodie) are waiting for grading.','/grading/inspections.html#46',1,'2026-11-02 12:30:00'),(109,123,46,'STAGE_CHANGE','Pieces ready for inspection','95 finished pieces of PO-2026-0073 (Winter Fleece Hoodie) are waiting for grading.','/grading/inspections.html#46',1,'2026-11-02 12:30:00'),(110,87,46,'GRADE_ASSIGNED','Quality check finished: PO-2026-0073','All 285 pieces of PO-2026-0073 (Winter Fleece Hoodie) are graded. Mark the order inspected, then pack and ship it.','/merchandiser/orders.html#46',1,'2026-11-04 10:32:00'),(111,86,46,'ORDER_STATUS','Order PO-2026-0073: Inspected','Your order PO-2026-0073 (Winter Fleece Hoodie) passed quality inspection and will be packed for shipping.','/buyer/orders.html#46',1,'2026-11-05 04:21:00'),(112,86,46,'ORDER_STATUS','Order PO-2026-0073 shipped','Your order PO-2026-0073 (Winter Fleece Hoodie) left the factory: 260 pcs in 13 cartons by Sea with MSC, BL MSC 290949. Invoice INV-0006 is issued.','/buyer/orders.html#46',1,'2026-11-06 04:11:00'),(113,87,46,'PAYMENT','Buyer payment to confirm','Buyer Niloy sent BDT 115,485.50 for INV-0006 from account •••• 9021 (ref TT-20261202-561984). Check the bank, then confirm it.','/merchandiser/invoices.html#6',1,'2026-11-13 10:42:00'),(114,86,46,'PAYMENT','Payment confirmed','Your payment of BDT 115,485.50 for INV-0006 reached our bank. Still to pay: BDT 115,485.50.','/buyer/orders.html#46',1,'2026-11-14 08:26:00'),(115,87,NULL,'INQUIRY','New inquiry','Buyer Niloy sent \"Denim Work Jacket\" for a quotation.','/merchandiser/inquiries.html#74',1,'2026-10-31 08:08:00'),(116,86,NULL,'QUOTATION','Quotation received','Your quotation for \"Denim Work Jacket\" is ready: BDT 1110.02 per piece. It is valid for 24 hours (until 3 Dec 2026, 01:44). Accept it to place the order.','/buyer/quotations.html',1,'2026-11-01 11:41:00'),(117,87,47,'QUOTATION','Quotation accepted','Buyer Niloy accepted the quotation for \"Denim Work Jacket\". Order PO-2026-0074 is confirmed.','/merchandiser/orders.html#47',1,'2026-11-02 06:07:00'),(118,86,47,'ORDER_STATUS','Order PO-2026-0074: Sampling','Your order PO-2026-0074 (Denim Work Jacket) is in sampling: we are making your sample.','/buyer/orders.html#47',1,'2026-11-03 03:42:00'),(119,86,47,'SAMPLE','Sample to review','We sent you the Fit sample for order PO-2026-0074 (Denim Work Jacket), tracking DHL 7978686. Please approve it or ask for changes.','/buyer/orders.html#47',1,'2026-11-05 05:48:00'),(120,87,47,'SAMPLE','Sample approved','Buyer Niloy approved the Fit sample of PO-2026-0074: \"Fit and colour are fine. Go ahead.\"','/merchandiser/samples.html#19',1,'2026-11-07 10:48:00'),(121,86,47,'ORDER_STATUS','Order PO-2026-0074: In Production','Your order PO-2026-0074 (Denim Work Jacket) is in production: cutting and sewing have started.','/buyer/orders.html#47',1,'2026-11-08 04:59:00'),(122,90,47,'ORDER_STATUS','Order in production','PO-2026-0074 (Denim Work Jacket, 165 pcs to make, 25 of them spare) moved to production. Plan it on a line.','/production/orders.html#47',1,'2026-11-08 04:59:00'),(123,94,47,'MATERIALS','Materials list for PO-2026-0074','The merchandiser saved the materials for PO-2026-0074 (Denim Work Jacket, 165 pcs to make): 8 materials to issue.','/store/issues.html#47',1,'2026-11-08 05:49:00'),(124,90,47,'MATERIALS','Materials ready: PO-2026-0074','The store gave out every material for PO-2026-0074 (Denim Work Jacket). Cutting can start.','/production/orders.html#47',1,'2026-11-08 08:47:00'),(125,89,47,'STAGE_CHANGE','Pieces ready for inspection','55 finished pieces of PO-2026-0074 (Denim Work Jacket) are waiting for grading.','/grading/inspections.html#47',1,'2026-11-12 12:49:00'),(126,123,47,'STAGE_CHANGE','Pieces ready for inspection','55 finished pieces of PO-2026-0074 (Denim Work Jacket) are waiting for grading.','/grading/inspections.html#47',1,'2026-11-12 12:49:00'),(127,89,47,'STAGE_CHANGE','Pieces ready for inspection','55 finished pieces of PO-2026-0074 (Denim Work Jacket) are waiting for grading.','/grading/inspections.html#47',1,'2026-11-13 12:11:00'),(128,123,47,'STAGE_CHANGE','Pieces ready for inspection','55 finished pieces of PO-2026-0074 (Denim Work Jacket) are waiting for grading.','/grading/inspections.html#47',1,'2026-11-13 12:11:00'),(129,89,47,'STAGE_CHANGE','Pieces ready for inspection','55 finished pieces of PO-2026-0074 (Denim Work Jacket) are waiting for grading.','/grading/inspections.html#47',1,'2026-11-14 12:51:00'),(130,123,47,'STAGE_CHANGE','Pieces ready for inspection','55 finished pieces of PO-2026-0074 (Denim Work Jacket) are waiting for grading.','/grading/inspections.html#47',1,'2026-11-14 12:51:00'),(131,87,47,'GRADE_ASSIGNED','Quality check finished: PO-2026-0074','All 165 pieces of PO-2026-0074 (Denim Work Jacket) are graded. Mark the order inspected, then pack and ship it.','/merchandiser/orders.html#47',1,'2026-11-16 10:54:00'),(132,86,47,'ORDER_STATUS','Order PO-2026-0074: Inspected','Your order PO-2026-0074 (Denim Work Jacket) passed quality inspection and will be packed for shipping.','/buyer/orders.html#47',1,'2026-11-17 04:23:00'),(133,87,NULL,'INQUIRY','New inquiry','Buyer Niloy sent \"Everyday Chino Pant\" for a quotation.','/merchandiser/inquiries.html#75',1,'2026-11-05 08:21:00'),(134,86,NULL,'QUOTATION','Quotation received','Your quotation for \"Everyday Chino Pant\" is ready: BDT 588.06 per piece. It is valid for 24 hours (until 3 Dec 2026, 01:44). Accept it to place the order.','/buyer/quotations.html',1,'2026-11-06 03:24:00'),(135,87,48,'QUOTATION','Quotation accepted','Buyer Niloy accepted the quotation for \"Everyday Chino Pant\". Order PO-2026-0075 is confirmed.','/merchandiser/orders.html#48',1,'2026-11-07 10:56:00'),(136,86,48,'ORDER_STATUS','Order PO-2026-0075: Sampling','Your order PO-2026-0075 (Everyday Chino Pant) is in sampling: we are making your sample.','/buyer/orders.html#48',1,'2026-11-08 09:26:00'),(137,86,48,'SAMPLE','Sample to review','We sent you the Fit sample for order PO-2026-0075 (Everyday Chino Pant), tracking DHL 7345762. Please approve it or ask for changes.','/buyer/orders.html#48',1,'2026-11-10 05:12:00'),(138,87,48,'SAMPLE','Sample approved','Buyer Niloy approved the Fit sample of PO-2026-0075: \"Fit and colour are fine. Go ahead.\"','/merchandiser/samples.html#20',1,'2026-11-12 10:25:00'),(139,86,48,'ORDER_STATUS','Order PO-2026-0075: In Production','Your order PO-2026-0075 (Everyday Chino Pant) is in production: cutting and sewing have started.','/buyer/orders.html#48',1,'2026-11-13 04:15:00'),(140,90,48,'ORDER_STATUS','Order in production','PO-2026-0075 (Everyday Chino Pant, 255 pcs to make, 25 of them spare) moved to production. Plan it on a line.','/production/orders.html#48',1,'2026-11-13 04:15:00'),(141,94,48,'MATERIALS','Materials list for PO-2026-0075','The merchandiser saved the materials for PO-2026-0075 (Everyday Chino Pant, 255 pcs to make): 9 materials to issue.','/store/issues.html#48',1,'2026-11-13 05:29:00'),(142,90,48,'MATERIALS','Materials ready: PO-2026-0075','The store gave out every material for PO-2026-0075 (Everyday Chino Pant). Cutting can start.','/production/orders.html#48',1,'2026-11-13 08:39:00'),(143,89,48,'STAGE_CHANGE','Pieces ready for inspection','85 finished pieces of PO-2026-0075 (Everyday Chino Pant) are waiting for grading.','/grading/inspections.html#48',1,'2026-11-17 12:46:00'),(144,123,48,'STAGE_CHANGE','Pieces ready for inspection','85 finished pieces of PO-2026-0075 (Everyday Chino Pant) are waiting for grading.','/grading/inspections.html#48',1,'2026-11-17 12:46:00'),(145,89,48,'STAGE_CHANGE','Pieces ready for inspection','85 finished pieces of PO-2026-0075 (Everyday Chino Pant) are waiting for grading.','/grading/inspections.html#48',1,'2026-11-18 12:28:00'),(146,123,48,'STAGE_CHANGE','Pieces ready for inspection','85 finished pieces of PO-2026-0075 (Everyday Chino Pant) are waiting for grading.','/grading/inspections.html#48',1,'2026-11-18 12:28:00'),(147,89,48,'STAGE_CHANGE','Pieces ready for inspection','85 finished pieces of PO-2026-0075 (Everyday Chino Pant) are waiting for grading.','/grading/inspections.html#48',1,'2026-11-19 12:16:00'),(148,123,48,'STAGE_CHANGE','Pieces ready for inspection','85 finished pieces of PO-2026-0075 (Everyday Chino Pant) are waiting for grading.','/grading/inspections.html#48',1,'2026-11-19 12:16:00'),(149,87,48,'GRADE_ASSIGNED','Quality check finished: PO-2026-0075','All 255 pieces of PO-2026-0075 (Everyday Chino Pant) are graded. Mark the order inspected, then pack and ship it.','/merchandiser/orders.html#48',1,'2026-11-21 10:26:00'),(150,86,48,'ORDER_STATUS','Order PO-2026-0075: Inspected','Your order PO-2026-0075 (Everyday Chino Pant) passed quality inspection and will be packed for shipping.','/buyer/orders.html#48',1,'2026-11-22 04:35:00'),(151,87,NULL,'INQUIRY','New inquiry','Buyer Niloy sent \"Crewneck Sweatshirt\" for a quotation.','/merchandiser/inquiries.html#76',1,'2026-11-11 06:34:00'),(152,86,NULL,'QUOTATION','Quotation received','Your quotation for \"Crewneck Sweatshirt\" is ready: BDT 739.65 per piece. It is valid for 24 hours (until 3 Dec 2026, 01:44). Accept it to place the order.','/buyer/quotations.html',1,'2026-11-12 07:23:00'),(153,87,49,'QUOTATION','Quotation accepted','Buyer Niloy accepted the quotation for \"Crewneck Sweatshirt\". Order PO-2026-0076 is confirmed.','/merchandiser/orders.html#49',1,'2026-11-13 08:06:00'),(154,86,49,'ORDER_STATUS','Order PO-2026-0076: Sampling','Your order PO-2026-0076 (Crewneck Sweatshirt) is in sampling: we are making your sample.','/buyer/orders.html#49',1,'2026-11-14 08:04:00'),(155,86,49,'SAMPLE','Sample to review','We sent you the Fit sample for order PO-2026-0076 (Crewneck Sweatshirt), tracking DHL 6863256. Please approve it or ask for changes.','/buyer/orders.html#49',1,'2026-11-16 06:07:00'),(156,87,49,'SAMPLE','Sample approved','Buyer Niloy approved the Fit sample of PO-2026-0076: \"Fit and colour are fine. Go ahead.\"','/merchandiser/samples.html#21',1,'2026-11-18 04:20:00'),(157,86,49,'ORDER_STATUS','Order PO-2026-0076: In Production','Your order PO-2026-0076 (Crewneck Sweatshirt) is in production: cutting and sewing have started.','/buyer/orders.html#49',1,'2026-11-19 04:46:00'),(158,90,49,'ORDER_STATUS','Order in production','PO-2026-0076 (Crewneck Sweatshirt, 285 pcs to make, 25 of them spare) moved to production. Plan it on a line.','/production/orders.html#49',1,'2026-11-19 04:46:00'),(159,94,49,'MATERIALS','Materials list for PO-2026-0076','The merchandiser saved the materials for PO-2026-0076 (Crewneck Sweatshirt, 285 pcs to make): 8 materials to issue.','/store/issues.html#49',1,'2026-11-19 05:48:00'),(160,90,49,'MATERIALS','Materials ready: PO-2026-0076','The store gave out every material for PO-2026-0076 (Crewneck Sweatshirt). Cutting can start.','/production/orders.html#49',1,'2026-11-19 08:35:00'),(161,89,49,'STAGE_CHANGE','Pieces ready for inspection','71 finished pieces of PO-2026-0076 (Crewneck Sweatshirt) are waiting for grading.','/grading/inspections.html#49',1,'2026-11-23 12:29:00'),(162,123,49,'STAGE_CHANGE','Pieces ready for inspection','71 finished pieces of PO-2026-0076 (Crewneck Sweatshirt) are waiting for grading.','/grading/inspections.html#49',1,'2026-11-23 12:29:00'),(163,89,49,'STAGE_CHANGE','Pieces ready for inspection','71 finished pieces of PO-2026-0076 (Crewneck Sweatshirt) are waiting for grading.','/grading/inspections.html#49',1,'2026-11-24 12:43:00'),(164,123,49,'STAGE_CHANGE','Pieces ready for inspection','71 finished pieces of PO-2026-0076 (Crewneck Sweatshirt) are waiting for grading.','/grading/inspections.html#49',1,'2026-11-24 12:43:00'),(165,89,49,'STAGE_CHANGE','Pieces ready for inspection','71 finished pieces of PO-2026-0076 (Crewneck Sweatshirt) are waiting for grading.','/grading/inspections.html#49',1,'2026-11-25 12:39:00'),(166,123,49,'STAGE_CHANGE','Pieces ready for inspection','71 finished pieces of PO-2026-0076 (Crewneck Sweatshirt) are waiting for grading.','/grading/inspections.html#49',1,'2026-11-25 12:39:00'),(167,87,NULL,'INQUIRY','New inquiry','Buyer Niloy sent \"Sport Jersey Tee\" for a quotation.','/merchandiser/inquiries.html#77',1,'2026-11-15 04:03:00'),(168,86,NULL,'QUOTATION','Quotation received','Your quotation for \"Sport Jersey Tee\" is ready: BDT 247.00 per piece. It is valid for 24 hours (until 3 Dec 2026, 01:44). Accept it to place the order.','/buyer/quotations.html',1,'2026-11-16 03:14:00'),(169,87,50,'QUOTATION','Quotation accepted','Buyer Niloy accepted the quotation for \"Sport Jersey Tee\". Order PO-2026-0077 is confirmed.','/merchandiser/orders.html#50',1,'2026-11-17 06:09:00'),(170,86,50,'ORDER_STATUS','Order PO-2026-0077: Sampling','Your order PO-2026-0077 (Sport Jersey Tee) is in sampling: we are making your sample.','/buyer/orders.html#50',1,'2026-11-18 03:23:00'),(171,86,50,'SAMPLE','Sample to review','We sent you the Fit sample for order PO-2026-0077 (Sport Jersey Tee), tracking DHL 7249332. Please approve it or ask for changes.','/buyer/orders.html#50',1,'2026-11-20 08:28:00'),(172,87,50,'SAMPLE','Sample approved','Buyer Niloy approved the Fit sample of PO-2026-0077: \"Fit and colour are fine. Go ahead.\"','/merchandiser/samples.html#22',1,'2026-11-22 06:39:00'),(173,86,50,'ORDER_STATUS','Order PO-2026-0077: In Production','Your order PO-2026-0077 (Sport Jersey Tee) is in production: cutting and sewing have started.','/buyer/orders.html#50',1,'2026-11-23 04:33:00'),(174,90,50,'ORDER_STATUS','Order in production','PO-2026-0077 (Sport Jersey Tee, 315 pcs to make, 25 of them spare) moved to production. Plan it on a line.','/production/orders.html#50',1,'2026-11-23 04:33:00'),(175,94,50,'MATERIALS','Materials list for PO-2026-0077','The merchandiser saved the materials for PO-2026-0077 (Sport Jersey Tee, 315 pcs to make): 8 materials to issue.','/store/issues.html#50',1,'2026-11-23 05:08:00'),(176,90,50,'MATERIALS','Materials ready: PO-2026-0077','The store gave out every material for PO-2026-0077 (Sport Jersey Tee). Cutting can start.','/production/orders.html#50',1,'2026-11-23 08:26:00'),(177,89,50,'STAGE_CHANGE','Pieces ready for inspection','26 finished pieces of PO-2026-0077 (Sport Jersey Tee) are waiting for grading.','/grading/inspections.html#50',1,'2026-11-27 12:48:00'),(178,123,50,'STAGE_CHANGE','Pieces ready for inspection','26 finished pieces of PO-2026-0077 (Sport Jersey Tee) are waiting for grading.','/grading/inspections.html#50',1,'2026-11-27 12:48:00'),(179,89,50,'STAGE_CHANGE','Pieces ready for inspection','26 finished pieces of PO-2026-0077 (Sport Jersey Tee) are waiting for grading.','/grading/inspections.html#50',1,'2026-11-28 12:54:00'),(180,123,50,'STAGE_CHANGE','Pieces ready for inspection','26 finished pieces of PO-2026-0077 (Sport Jersey Tee) are waiting for grading.','/grading/inspections.html#50',1,'2026-11-28 12:54:00'),(181,89,50,'STAGE_CHANGE','Pieces ready for inspection','26 finished pieces of PO-2026-0077 (Sport Jersey Tee) are waiting for grading.','/grading/inspections.html#50',1,'2026-11-29 12:06:00'),(182,123,50,'STAGE_CHANGE','Pieces ready for inspection','26 finished pieces of PO-2026-0077 (Sport Jersey Tee) are waiting for grading.','/grading/inspections.html#50',1,'2026-11-29 12:06:00'),(183,87,NULL,'INQUIRY','New inquiry','Buyer Niloy sent \"Cargo Shorts\" for a quotation.','/merchandiser/inquiries.html#78',1,'2026-11-19 10:45:00'),(184,86,NULL,'QUOTATION','Quotation received','Your quotation for \"Cargo Shorts\" is ready: BDT 380.77 per piece. It is valid for 24 hours (until 3 Dec 2026, 01:44). Accept it to place the order.','/buyer/quotations.html',1,'2026-11-20 06:34:00'),(185,87,51,'QUOTATION','Quotation accepted','Buyer Niloy accepted the quotation for \"Cargo Shorts\". Order PO-2026-0078 is confirmed.','/merchandiser/orders.html#51',1,'2026-11-21 09:08:00'),(186,86,51,'ORDER_STATUS','Order PO-2026-0078: Sampling','Your order PO-2026-0078 (Cargo Shorts) is in sampling: we are making your sample.','/buyer/orders.html#51',1,'2026-11-22 06:47:00'),(187,86,51,'SAMPLE','Sample to review','We sent you the Fit sample for order PO-2026-0078 (Cargo Shorts), tracking DHL 3897334. Please approve it or ask for changes.','/buyer/orders.html#51',1,'2026-11-24 06:02:00'),(188,87,51,'SAMPLE','Sample approved','Buyer Niloy approved the Fit sample of PO-2026-0078: \"Fit and colour are fine. Go ahead.\"','/merchandiser/samples.html#23',1,'2026-11-26 03:25:00'),(189,86,51,'ORDER_STATUS','Order PO-2026-0078: In Production','Your order PO-2026-0078 (Cargo Shorts) is in production: cutting and sewing have started.','/buyer/orders.html#51',1,'2026-11-27 04:24:00'),(190,90,51,'ORDER_STATUS','Order in production','PO-2026-0078 (Cargo Shorts, 195 pcs to make, 25 of them spare) moved to production. Plan it on a line.','/production/orders.html#51',1,'2026-11-27 04:24:00'),(191,94,51,'MATERIALS','Materials list for PO-2026-0078','The merchandiser saved the materials for PO-2026-0078 (Cargo Shorts, 195 pcs to make): 9 materials to issue.','/store/issues.html#51',1,'2026-11-27 05:42:00'),(192,90,51,'MATERIALS','Materials ready: PO-2026-0078','The store gave out every material for PO-2026-0078 (Cargo Shorts). Cutting can start.','/production/orders.html#51',1,'2026-11-27 08:13:00'),(193,87,NULL,'INQUIRY','New inquiry','Buyer Niloy sent \"Club Polo\" for a quotation.','/merchandiser/inquiries.html#79',1,'2026-11-22 10:11:00'),(194,86,NULL,'QUOTATION','Quotation received','Your quotation for \"Club Polo\" is ready: BDT 414.24 per piece. It is valid for 24 hours (until 3 Dec 2026, 01:44). Accept it to place the order.','/buyer/quotations.html',1,'2026-11-23 05:32:00'),(195,87,52,'QUOTATION','Quotation accepted','Buyer Niloy accepted the quotation for \"Club Polo\". Order PO-2026-0079 is confirmed.','/merchandiser/orders.html#52',1,'2026-11-24 09:08:00'),(196,86,52,'ORDER_STATUS','Order PO-2026-0079: Sampling','Your order PO-2026-0079 (Club Polo) is in sampling: we are making your sample.','/buyer/orders.html#52',1,'2026-11-25 09:21:00'),(197,86,52,'SAMPLE','Sample to review','We sent you the Fit sample for order PO-2026-0079 (Club Polo), tracking DHL 6424127. Please approve it or ask for changes.','/buyer/orders.html#52',1,'2026-11-27 07:07:00'),(198,87,NULL,'INQUIRY','New inquiry','Buyer Niloy sent \"Pocket Tee\" for a quotation.','/merchandiser/inquiries.html#80',1,'2026-11-25 08:23:00'),(199,86,NULL,'QUOTATION','Quotation received','Your quotation for \"Pocket Tee\" is ready: BDT 270.34 per piece. It is valid for 24 hours (until 3 Dec 2026, 01:44). Accept it to place the order.','/buyer/quotations.html',1,'2026-11-26 04:37:00'),(200,87,53,'QUOTATION','Quotation accepted','Buyer Niloy accepted the quotation for \"Pocket Tee\". Order PO-2026-0080 is confirmed.','/merchandiser/orders.html#53',1,'2026-11-27 04:56:00'),(201,86,53,'ORDER_STATUS','Order PO-2026-0080: Sampling','Your order PO-2026-0080 (Pocket Tee) is in sampling: we are making your sample.','/buyer/orders.html#53',1,'2026-11-28 11:42:00'),(202,87,NULL,'INQUIRY','New inquiry','Buyer Niloy sent \"Rain Jacket\" for a quotation.','/merchandiser/inquiries.html#81',1,'2026-11-27 11:51:00'),(203,86,NULL,'QUOTATION','Quotation received','Your quotation for \"Rain Jacket\" is ready: BDT 946.54 per piece. It is valid for 24 hours (until 3 Dec 2026, 01:44). Accept it to place the order.','/buyer/quotations.html',1,'2026-11-28 04:42:00'),(204,87,54,'QUOTATION','Quotation accepted','Buyer Niloy accepted the quotation for \"Rain Jacket\". Order PO-2026-0081 is confirmed.','/merchandiser/orders.html#54',1,'2026-11-29 03:52:00'),(205,87,NULL,'INQUIRY','New inquiry','Buyer Niloy sent \"Linen Look Shirt\" for a quotation.','/merchandiser/inquiries.html#82',1,'2026-11-28 07:49:00'),(206,86,NULL,'QUOTATION','Quotation received','Your quotation for \"Linen Look Shirt\" is ready: BDT 505.01 per piece. It is valid for 24 hours (until 3 Dec 2026, 01:44). Accept it to place the order.','/buyer/quotations.html',1,'2026-11-29 08:00:00'),(207,87,55,'QUOTATION','Quotation accepted','Buyer Niloy accepted the quotation for \"Linen Look Shirt\". Order PO-2026-0082 is confirmed.','/merchandiser/orders.html#55',0,'2026-11-30 07:56:00'),(208,87,NULL,'INQUIRY','New inquiry','Buyer Niloy sent \"Basic Shorts\" for a quotation.','/merchandiser/inquiries.html#83',1,'2026-11-09 11:44:00'),(209,86,NULL,'QUOTATION','Quotation received','Your quotation for \"Basic Shorts\" is ready: BDT 395.41 per piece. It is valid for 24 hours (until 3 Dec 2026, 01:44). Accept it to place the order.','/buyer/quotations.html',1,'2026-11-10 11:55:00'),(210,87,56,'QUOTATION','Quotation accepted','Buyer Niloy accepted the quotation for \"Basic Shorts\". Order PO-2026-0083 is confirmed.','/merchandiser/orders.html#56',1,'2026-11-11 11:23:00'),(211,86,56,'ORDER_STATUS','Order PO-2026-0083: Sampling','Your order PO-2026-0083 (Basic Shorts) is in sampling: we are making your sample.','/buyer/orders.html#56',1,'2026-11-12 10:09:00'),(212,86,56,'ORDER_STATUS','Order PO-2026-0083 cancelled','Your order PO-2026-0083 (Basic Shorts) was cancelled. Reason: The buyer\'s spring range was dropped by their customer.','/buyer/orders.html#56',1,'2026-11-15 03:35:00'),(213,90,56,'ORDER_STATUS','Order cancelled: PO-2026-0083','PO-2026-0083 (Basic Shorts) was cancelled: stop work on it. Its sewing line is free again.','/production/orders.html#56',1,'2026-11-15 03:35:00'),(214,94,56,'MATERIALS','Order cancelled: PO-2026-0083','PO-2026-0083 (Basic Shorts) was cancelled. Don\'t give it more materials; take back what the floor didn\'t use (stock in: \"Returned from the floor\").','/store/issues.html#56',1,'2026-11-15 03:35:00'),(215,87,46,'PAYMENT','Buyer payment to confirm','Buyer Niloy sent BDT 115,485.50 for INV-0006 from account •••• 9021 (ref TT-20261202-138136). Check the bank, then confirm it.','/merchandiser/invoices.html#6',0,'2026-12-01 09:55:00'),(216,87,NULL,'INQUIRY','New inquiry','Buyer Niloy sent \"Summer Tee Pack\" for a quotation.','/merchandiser/inquiries.html#84',0,'2026-11-30 03:28:00'),(217,87,NULL,'INQUIRY','New inquiry','Buyer Niloy sent \"Team Hoodie\" for a quotation.','/merchandiser/inquiries.html#85',0,'2026-12-01 06:29:00'),(218,87,NULL,'INQUIRY','New inquiry','Buyer Niloy sent \"Kids Polo\" for a quotation.','/merchandiser/inquiries.html#86',0,'2026-12-01 19:39:28'),(219,87,NULL,'INQUIRY','New inquiry','Buyer Niloy sent \"Logo Polo\" for a quotation.','/merchandiser/inquiries.html#87',0,'2026-12-01 07:06:00'),(220,86,NULL,'QUOTATION','Quotation received','Your quotation for \"Logo Polo\" is ready: BDT 395.20 per piece. It is valid for 24 hours (until 3 Dec 2026, 01:44). Accept it to place the order.','/buyer/quotations.html',0,'2026-12-01 19:39:28'),(221,87,NULL,'INQUIRY','New inquiry','Buyer Niloy sent \"Festival Tee\" for a quotation.','/merchandiser/inquiries.html#88',1,'2026-11-23 09:41:00'),(222,86,NULL,'QUOTATION','Quotation received','Your quotation for \"Festival Tee\" is ready: BDT 247.46 per piece. It is valid for 24 hours (until 3 Dec 2026, 01:44). Accept it to place the order.','/buyer/quotations.html',1,'2026-11-24 07:40:00'),(223,87,NULL,'QUOTATION','Quotation rejected','Buyer Niloy rejected the quotation for \"Festival Tee\". The inquiry is open again.','/merchandiser/inquiries.html#88',1,'2026-11-24 11:28:00'),(224,87,NULL,'INQUIRY','New inquiry','Buyer Niloy sent \"Sequin Party Shirt\" for a quotation.','/merchandiser/inquiries.html#89',1,'2026-11-18 07:27:00'),(225,94,NULL,'SHOP_ORDER','New shop order SO-0002','SO-0002 is paid (bKash): 4 pieces to Dhaka, EXPRESS. Pack and dispatch it.','/store/shop-orders.html#2',1,'2026-11-19 05:41:00'),(226,107,NULL,'PAYMENT','Payment received for SO-0002','We received BDT 1530.38 by bKash (transaction BTCJY7HZ4Y). We are packing your order.','/shop/orders.html#2',1,'2026-11-19 05:41:00'),(227,107,NULL,'SHOP_ORDER','Your order SO-0002 is on its way','We handed SO-0002 to Pathao Courier. Tracking code: GOMS-SO0002-Q47T.','/shop/orders.html#2',1,'2026-11-20 06:27:00'),(228,107,NULL,'SHOP_ORDER','Order SO-0002 delivered','Your order SO-0002 was delivered. Thank you for shopping with us.','/shop/orders.html#2',1,'2026-11-21 07:04:00'),(229,94,NULL,'SHOP_ORDER','New shop order SO-0003','SO-0003: 6 pieces to Dhaka, cash on delivery. Pack and dispatch it.','/store/shop-orders.html#3',1,'2026-11-21 05:52:00'),(230,107,NULL,'SHOP_ORDER','Your order SO-0003 is on its way','We handed SO-0003 to Steadfast Courier. Tracking code: GOMS-SO0003-S9L4. Please keep the cash ready for the courier.','/shop/orders.html#3',1,'2026-11-22 06:52:00'),(231,107,NULL,'SHOP_ORDER','Order SO-0003 delivered','Your order SO-0003 was delivered and paid in cash. Thank you for shopping with us.','/shop/orders.html#3',1,'2026-11-23 07:56:00'),(232,94,NULL,'SHOP_ORDER','New shop order SO-0004','SO-0004 is paid (Nagad): 1 pieces to Dhaka. Pack and dispatch it.','/store/shop-orders.html#4',1,'2026-11-23 05:26:00'),(233,107,NULL,'PAYMENT','Payment received for SO-0004','We received BDT 233.19 by Nagad (transaction NQ95P6D34W). We are packing your order.','/shop/orders.html#4',1,'2026-11-23 05:26:00'),(234,107,NULL,'SHOP_ORDER','Your order SO-0004 is on its way','We handed SO-0004 to RedX. Tracking code: GOMS-SO0004-J85C.','/shop/orders.html#4',1,'2026-11-24 06:46:00'),(235,107,NULL,'SHOP_ORDER','Order SO-0004 delivered','Your order SO-0004 was delivered. Thank you for shopping with us.','/shop/orders.html#4',1,'2026-11-25 07:03:00'),(236,94,NULL,'SHOP_ORDER','New shop order SO-0005','SO-0005 is paid (bKash): 1 pieces to Dhaka. Pack and dispatch it.','/store/shop-orders.html#5',1,'2026-11-25 05:04:00'),(237,107,NULL,'PAYMENT','Payment received for SO-0005','We received BDT 449.30 by bKash (transaction BWTLQFM6FC). We are packing your order.','/shop/orders.html#5',1,'2026-11-25 05:04:00'),(238,107,NULL,'SHOP_ORDER','Your order SO-0005 is on its way','We handed SO-0005 to Pathao Courier. Tracking code: GOMS-SO0005-VGVM.','/shop/orders.html#5',1,'2026-11-26 06:54:00'),(239,107,NULL,'SHOP_ORDER','Order SO-0005 delivered','Your order SO-0005 was delivered. Thank you for shopping with us.','/shop/orders.html#5',1,'2026-11-27 07:45:00'),(240,94,NULL,'SHOP_ORDER','New shop order SO-0006','SO-0006: 5 pieces to Dhaka, cash on delivery, EXPRESS. Pack and dispatch it.','/store/shop-orders.html#6',1,'2026-11-27 05:43:00'),(241,94,NULL,'SHOP_ORDER','New shop order SO-0007','SO-0007 is paid (bKash): 2 pieces to Dhaka. Pack and dispatch it.','/store/shop-orders.html#7',1,'2026-11-28 05:24:00'),(242,107,NULL,'PAYMENT','Payment received for SO-0007','We received BDT 1202.43 by bKash (transaction B2PVDB3U8K). We are packing your order.','/shop/orders.html#7',1,'2026-11-28 05:24:00'),(243,107,NULL,'SHOP_ORDER','Your order SO-0007 is on its way','We handed SO-0007 to Sundarban Courier. Tracking code: GOMS-SO0007-SUFU.','/shop/orders.html#7',1,'2026-11-29 06:31:00'),(244,94,NULL,'SHOP_ORDER','New shop order SO-0008','SO-0008 is paid (Nagad): 2 pieces to Dhaka. Pack and dispatch it.','/store/shop-orders.html#8',0,'2026-11-30 05:27:00'),(245,107,NULL,'PAYMENT','Payment received for SO-0008','We received BDT 497.36 by Nagad (transaction NUW6XAV4ZK). We are packing your order.','/shop/orders.html#8',0,'2026-11-30 05:27:00'),(246,107,NULL,'SHOP_ORDER','Your order SO-0008 is on its way','We handed SO-0008 to RedX. Tracking code: GOMS-SO0008-K5M4.','/shop/orders.html#8',0,'2026-12-01 06:23:00'),(247,94,NULL,'SHOP_ORDER','New shop order SO-0009','SO-0009 is paid (bKash): 2 pieces to Dhaka. Pack and dispatch it.','/store/shop-orders.html#9',0,'2026-12-01 05:03:00'),(248,107,NULL,'PAYMENT','Payment received for SO-0009','We received BDT 497.36 by bKash (transaction BF2LC9FBEU). We are packing your order.','/shop/orders.html#9',0,'2026-12-01 05:03:00'),(249,94,NULL,'SHOP_ORDER','New shop order SO-0010','SO-0010: 4 pieces to Dhaka, cash on delivery. Pack and dispatch it.','/store/shop-orders.html#10',0,'2026-12-01 19:39:37'),(250,90,49,'DEADLINE_MISSED','Production deadline missed: PO-2026-0076 (1 Dec 2026)','PO-2026-0076 (Crewneck Sweatshirt) on Line 2 should have been finished on 1 Dec 2026: 213 of 285 pieces are finished. Change the plan or speed it up.','/production/orders.html#49',0,'2026-12-01 19:44:51'),(251,87,49,'DEADLINE_MISSED','Production deadline missed: PO-2026-0076 (1 Dec 2026)','PO-2026-0076 (Crewneck Sweatshirt) on Line 2 should have been finished on 1 Dec 2026: 213 of 285 pieces are finished. Change the plan or speed it up.','/merchandiser/orders.html#49',0,'2026-12-01 19:44:51'),(252,87,45,'INVOICE','Invoice overdue: INV-0005','INV-0005 for Buyer Niloy was due on 26 Nov 2026 and isn\'t fully paid. Remind the buyer.','/merchandiser/invoices.html#5',0,'2026-12-01 19:44:51'),(253,90,50,'DEADLINE_MISSED','Production deadline missed: PO-2026-0077 (5 Dec 2026)','PO-2026-0077 (Sport Jersey Tee) on Line 3 should have been finished on 5 Dec 2026: 78 of 315 pieces are finished. Change the plan or speed it up.','/production/orders.html#50',0,'2026-12-05 18:04:55'),(254,87,50,'DEADLINE_MISSED','Production deadline missed: PO-2026-0077 (5 Dec 2026)','PO-2026-0077 (Sport Jersey Tee) on Line 3 should have been finished on 5 Dec 2026: 78 of 315 pieces are finished. Change the plan or speed it up.','/merchandiser/orders.html#50',0,'2026-12-05 18:04:55');
/*!40000 ALTER TABLE `notifications` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `order_status_history`
--

DROP TABLE IF EXISTS `order_status_history`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `order_status_history` (
  `history_id` bigint NOT NULL AUTO_INCREMENT,
  `po_id` bigint NOT NULL,
  `changed_by` bigint NOT NULL,
  `from_status` varchar(30) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `to_status` varchar(30) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `changed_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`history_id`),
  KEY `changed_by` (`changed_by`),
  KEY `idx_history_po` (`po_id`,`changed_at`),
  CONSTRAINT `order_status_history_ibfk_1` FOREIGN KEY (`po_id`) REFERENCES `purchase_orders` (`po_id`),
  CONSTRAINT `order_status_history_ibfk_2` FOREIGN KEY (`changed_by`) REFERENCES `users` (`user_id`)
) ENGINE=InnoDB AUTO_INCREMENT=119 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `order_status_history`
--

LOCK TABLES `order_status_history` WRITE;
/*!40000 ALTER TABLE `order_status_history` DISABLE KEYS */;
INSERT INTO `order_status_history` VALUES (65,42,86,NULL,'Confirmed','2026-11-27 17:42:43'),(66,42,87,'Confirmed','Sampling','2026-11-27 17:44:06'),(67,42,87,'Sampling','In Production','2026-11-27 17:51:58'),(68,42,87,'In Production','Inspected','2026-11-27 18:10:36'),(69,42,87,'Inspected','Shipped','2026-11-27 18:20:21'),(70,42,87,'Shipped','Closed','2026-11-27 18:29:38'),(71,43,86,NULL,'Confirmed','2026-09-29 11:45:00'),(72,43,87,'Confirmed','Sampling','2026-09-30 05:29:00'),(73,43,87,'Sampling','In Production','2026-10-05 04:37:00'),(74,43,87,'In Production','Inspected','2026-10-14 04:01:00'),(75,43,87,'Inspected','Shipped','2026-10-15 09:23:00'),(76,43,87,'Shipped','Closed','2026-10-27 03:05:00'),(77,44,86,NULL,'Confirmed','2026-10-07 03:02:00'),(78,44,87,'Confirmed','Sampling','2026-10-08 04:35:00'),(79,44,87,'Sampling','In Production','2026-10-13 04:38:00'),(80,44,87,'In Production','Inspected','2026-10-22 04:56:00'),(81,44,87,'Inspected','Shipped','2026-10-23 04:48:00'),(82,44,87,'Shipped','Closed','2026-11-04 05:01:00'),(83,45,86,NULL,'Confirmed','2026-10-11 04:29:00'),(84,45,87,'Confirmed','Sampling','2026-10-12 11:11:00'),(85,45,87,'Sampling','In Production','2026-10-17 04:18:00'),(86,45,87,'In Production','Inspected','2026-10-26 04:44:00'),(87,45,87,'Inspected','Shipped','2026-10-27 08:46:00'),(88,46,86,NULL,'Confirmed','2026-10-21 04:12:00'),(89,46,87,'Confirmed','Sampling','2026-10-22 05:38:00'),(90,46,87,'Sampling','In Production','2026-10-27 04:17:00'),(91,46,87,'In Production','Inspected','2026-11-05 04:21:00'),(92,46,87,'Inspected','Shipped','2026-11-06 04:11:00'),(93,47,86,NULL,'Confirmed','2026-11-02 06:07:00'),(94,47,87,'Confirmed','Sampling','2026-11-03 03:42:00'),(95,47,87,'Sampling','In Production','2026-11-08 04:59:00'),(96,47,87,'In Production','Inspected','2026-11-17 04:23:00'),(97,48,86,NULL,'Confirmed','2026-11-07 10:56:00'),(98,48,87,'Confirmed','Sampling','2026-11-08 09:26:00'),(99,48,87,'Sampling','In Production','2026-11-13 04:15:00'),(100,48,87,'In Production','Inspected','2026-11-22 04:35:00'),(101,49,86,NULL,'Confirmed','2026-11-13 08:06:00'),(102,49,87,'Confirmed','Sampling','2026-11-14 08:04:00'),(103,49,87,'Sampling','In Production','2026-11-19 04:46:00'),(104,50,86,NULL,'Confirmed','2026-11-17 06:09:00'),(105,50,87,'Confirmed','Sampling','2026-11-18 03:23:00'),(106,50,87,'Sampling','In Production','2026-11-23 04:33:00'),(107,51,86,NULL,'Confirmed','2026-11-21 09:08:00'),(108,51,87,'Confirmed','Sampling','2026-11-22 06:47:00'),(109,51,87,'Sampling','In Production','2026-11-27 04:24:00'),(110,52,86,NULL,'Confirmed','2026-11-24 09:08:00'),(111,52,87,'Confirmed','Sampling','2026-11-25 09:21:00'),(112,53,86,NULL,'Confirmed','2026-11-27 04:56:00'),(113,53,87,'Confirmed','Sampling','2026-11-28 11:42:00'),(114,54,86,NULL,'Confirmed','2026-11-29 03:52:00'),(115,55,86,NULL,'Confirmed','2026-11-30 07:56:00'),(116,56,86,NULL,'Confirmed','2026-11-11 11:23:00'),(117,56,87,'Confirmed','Sampling','2026-11-12 10:09:00'),(118,56,87,'Sampling','Cancelled','2026-11-15 03:35:00');
/*!40000 ALTER TABLE `order_status_history` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `packing_lists`
--

DROP TABLE IF EXISTS `packing_lists`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `packing_lists` (
  `packing_list_id` bigint NOT NULL AUTO_INCREMENT,
  `shipment_id` bigint NOT NULL,
  `created_on` date NOT NULL,
  `pcs_per_carton` int NOT NULL DEFAULT '1',
  `kg_per_piece` decimal(6,3) NOT NULL DEFAULT '0.000',
  PRIMARY KEY (`packing_list_id`),
  UNIQUE KEY `shipment_id` (`shipment_id`),
  CONSTRAINT `packing_lists_ibfk_1` FOREIGN KEY (`shipment_id`) REFERENCES `shipments` (`shipment_id`) ON DELETE CASCADE,
  CONSTRAINT `packing_lists_chk_1` CHECK ((`pcs_per_carton` > 0))
) ENGINE=InnoDB AUTO_INCREMENT=9 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `packing_lists`
--

LOCK TABLES `packing_lists` WRITE;
/*!40000 ALTER TABLE `packing_lists` DISABLE KEYS */;
INSERT INTO `packing_lists` VALUES (3,1,'2026-11-28',24,0.250),(4,2,'2026-10-14',24,0.300),(5,3,'2026-10-22',24,0.300),(6,4,'2026-10-26',24,0.300),(7,5,'2026-11-05',24,0.700),(8,6,'2026-11-17',24,0.900);
/*!40000 ALTER TABLE `packing_lists` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `password_reset_tokens`
--

DROP TABLE IF EXISTS `password_reset_tokens`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `password_reset_tokens` (
  `token_id` bigint NOT NULL AUTO_INCREMENT,
  `user_id` bigint NOT NULL,
  `token_hash` varchar(255) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `expires_at` datetime NOT NULL,
  `used_at` datetime DEFAULT NULL,
  `attempts` int NOT NULL DEFAULT '0',
  `sent_at` datetime NOT NULL,
  PRIMARY KEY (`token_id`),
  KEY `user_id` (`user_id`),
  CONSTRAINT `password_reset_tokens_ibfk_1` FOREIGN KEY (`user_id`) REFERENCES `users` (`user_id`) ON DELETE CASCADE
) ENGINE=InnoDB AUTO_INCREMENT=3 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `password_reset_tokens`
--

LOCK TABLES `password_reset_tokens` WRITE;
/*!40000 ALTER TABLE `password_reset_tokens` DISABLE KEYS */;
/*!40000 ALTER TABLE `password_reset_tokens` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `payment_methods`
--

DROP TABLE IF EXISTS `payment_methods`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `payment_methods` (
  `method_id` int NOT NULL AUTO_INCREMENT,
  `name` enum('bKash','Nagad','Card','COD') CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `is_active` tinyint(1) NOT NULL DEFAULT '1',
  PRIMARY KEY (`method_id`),
  UNIQUE KEY `name` (`name`)
) ENGINE=InnoDB AUTO_INCREMENT=5 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `payment_methods`
--

LOCK TABLES `payment_methods` WRITE;
/*!40000 ALTER TABLE `payment_methods` DISABLE KEYS */;
INSERT INTO `payment_methods` VALUES (1,'bKash',1),(2,'Nagad',1),(3,'Card',1),(4,'COD',1);
/*!40000 ALTER TABLE `payment_methods` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `payments`
--

DROP TABLE IF EXISTS `payments`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `payments` (
  `payment_id` bigint NOT NULL AUTO_INCREMENT,
  `local_order_id` bigint NOT NULL,
  `invoice_id` bigint DEFAULT NULL,
  `method_id` int NOT NULL,
  `amount` decimal(12,2) NOT NULL,
  `txn_ref` varchar(100) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `account_hint` varchar(40) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `status` enum('Pending','Success','Failed') CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL DEFAULT 'Pending',
  `failure_reason` varchar(255) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `paid_at` datetime DEFAULT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`payment_id`),
  KEY `local_order_id` (`local_order_id`),
  KEY `invoice_id` (`invoice_id`),
  KEY `method_id` (`method_id`),
  CONSTRAINT `payments_ibfk_1` FOREIGN KEY (`local_order_id`) REFERENCES `local_orders` (`local_order_id`),
  CONSTRAINT `payments_ibfk_2` FOREIGN KEY (`invoice_id`) REFERENCES `invoices` (`invoice_id`),
  CONSTRAINT `payments_ibfk_3` FOREIGN KEY (`method_id`) REFERENCES `payment_methods` (`method_id`),
  CONSTRAINT `payments_chk_1` CHECK ((`amount` > 0)),
  CONSTRAINT `payments_chk_2` CHECK (((`status` <> _utf8mb4'Success') or (`paid_at` is not null)))
) ENGINE=InnoDB AUTO_INCREMENT=11 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `payments`
--

LOCK TABLES `payments` WRITE;
/*!40000 ALTER TABLE `payments` DISABLE KEYS */;
INSERT INTO `payments` VALUES (1,1,NULL,4,822.74,'COD-SO-0001',NULL,'Success',NULL,'2026-11-28 00:35:16','2026-11-27 18:32:04'),(2,2,NULL,1,1530.38,'BTCJY7HZ4Y','017•••••420','Success',NULL,'2026-11-19 11:41:00','2026-11-19 05:41:00'),(3,3,NULL,4,2134.45,'COD-SO-0003',NULL,'Success',NULL,'2026-12-02 01:44:32','2026-11-21 05:52:00'),(4,4,NULL,2,233.19,'NQ95P6D34W','017•••••420','Success',NULL,'2026-11-23 11:26:00','2026-11-23 05:26:00'),(5,5,NULL,1,449.30,'BWTLQFM6FC','017•••••420','Success',NULL,'2026-11-25 11:04:00','2026-11-25 05:04:00'),(6,6,NULL,4,4132.53,NULL,NULL,'Failed','Order cancelled','2026-11-27 11:43:00','2026-11-27 05:43:00'),(7,7,NULL,1,1202.43,'B2PVDB3U8K','017•••••420','Success',NULL,'2026-11-28 11:24:00','2026-11-28 05:24:00'),(8,8,NULL,2,497.36,'NUW6XAV4ZK','017•••••420','Success',NULL,'2026-11-30 11:27:00','2026-11-30 05:27:00'),(9,9,NULL,1,497.36,'BF2LC9FBEU','017•••••420','Success',NULL,'2026-12-01 11:03:00','2026-12-01 05:03:00'),(10,10,NULL,4,3302.31,NULL,NULL,'Pending',NULL,'2026-12-02 01:39:37','2026-12-01 19:39:37');
/*!40000 ALTER TABLE `payments` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `pending_registrations`
--

DROP TABLE IF EXISTS `pending_registrations`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `pending_registrations` (
  `pending_id` bigint NOT NULL AUTO_INCREMENT,
  `email` varchar(160) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `username` varchar(80) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `password_hash` varchar(255) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `full_name` varchar(120) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `phone` varchar(20) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `address` text CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `role_id` int NOT NULL,
  `code_hash` char(64) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `expires_at` datetime NOT NULL,
  `attempts` int NOT NULL DEFAULT '0',
  `sent_at` datetime NOT NULL,
  PRIMARY KEY (`pending_id`),
  UNIQUE KEY `email` (`email`),
  KEY `role_id` (`role_id`),
  CONSTRAINT `pending_registrations_ibfk_1` FOREIGN KEY (`role_id`) REFERENCES `roles` (`role_id`)
) ENGINE=InnoDB AUTO_INCREMENT=38 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `pending_registrations`
--

LOCK TABLES `pending_registrations` WRITE;
/*!40000 ALTER TABLE `pending_registrations` DISABLE KEYS */;
/*!40000 ALTER TABLE `pending_registrations` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `po_items`
--

DROP TABLE IF EXISTS `po_items`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `po_items` (
  `po_item_id` bigint NOT NULL AUTO_INCREMENT,
  `style_id` bigint NOT NULL,
  `color` varchar(60) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `size` varchar(30) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `quantity` int NOT NULL,
  `extra_qty` int NOT NULL DEFAULT '0',
  PRIMARY KEY (`po_item_id`),
  UNIQUE KEY `style_id` (`style_id`,`color`,`size`),
  CONSTRAINT `po_items_ibfk_1` FOREIGN KEY (`style_id`) REFERENCES `po_styles` (`style_id`) ON DELETE CASCADE,
  CONSTRAINT `po_items_chk_1` CHECK ((`quantity` > 0)),
  CONSTRAINT `po_items_chk_2` CHECK ((`extra_qty` >= 0))
) ENGINE=InnoDB AUTO_INCREMENT=156 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `po_items`
--

LOCK TABLES `po_items` WRITE;
/*!40000 ALTER TABLE `po_items` DISABLE KEYS */;
INSERT INTO `po_items` VALUES (83,42,'Charcoal','M',100,0),(84,42,'Charcoal','L',100,0),(85,42,'Charcoal','XL',100,0),(86,43,'White','S',60,5),(87,43,'White','M',120,6),(88,43,'White','L',120,6),(89,43,'White','XL',70,5),(90,43,'White','2XL',30,5),(91,44,'Navy Blue','S',40,5),(92,44,'Navy Blue','M',90,5),(93,44,'Navy Blue','L',90,5),(94,44,'Navy Blue','XL',50,5),(95,44,'Navy Blue','2XL',20,5),(96,45,'Blue','S',30,5),(97,45,'Blue','M',70,5),(98,45,'Blue','L',70,5),(99,45,'Blue','XL',40,5),(100,45,'Blue','2XL',20,5),(101,46,'Grey','S',40,5),(102,46,'Grey','M',80,5),(103,46,'Grey','L',80,5),(104,46,'Grey','XL',40,5),(105,46,'Grey','2XL',20,5),(106,47,'Blue','S',20,5),(107,47,'Blue','M',40,5),(108,47,'Blue','L',40,5),(109,47,'Blue','XL',30,5),(110,47,'Blue','2XL',10,5),(111,48,'Beige','30',30,5),(112,48,'Beige','32',70,5),(113,48,'Beige','34',70,5),(114,48,'Beige','36',40,5),(115,48,'Beige','38',20,5),(116,49,'Black','S',40,5),(117,49,'Black','M',80,5),(118,49,'Black','L',80,5),(119,49,'Black','XL',40,5),(120,49,'Black','2XL',20,5),(121,50,'Red','S',40,5),(122,50,'Red','M',90,5),(123,50,'Red','L',90,5),(124,50,'Red','XL',50,5),(125,50,'Red','2XL',20,5),(126,51,'Green','30',30,5),(127,51,'Green','32',50,5),(128,51,'Green','34',50,5),(129,51,'Green','36',30,5),(130,51,'Green','38',10,5),(131,52,'Red','S',30,5),(132,52,'Red','M',60,5),(133,52,'Red','L',60,5),(134,52,'Red','XL',30,5),(135,52,'Red','2XL',20,5),(136,53,'Yellow','S',20,5),(137,53,'Yellow','M',50,5),(138,53,'Yellow','L',50,5),(139,53,'Yellow','XL',30,5),(140,53,'Yellow','2XL',10,5),(141,54,'Black','S',20,5),(142,54,'Black','M',40,5),(143,54,'Black','L',40,5),(144,54,'Black','XL',20,5),(145,54,'Black','2XL',10,5),(146,55,'Beige','S',20,5),(147,55,'Beige','M',50,5),(148,55,'Beige','L',50,5),(149,55,'Beige','XL',30,5),(150,55,'Beige','2XL',10,5),(151,56,'Grey','30',30,5),(152,56,'Grey','32',60,5),(153,56,'Grey','34',60,5),(154,56,'Grey','36',30,5),(155,56,'Grey','38',20,5);
/*!40000 ALTER TABLE `po_items` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `po_styles`
--

DROP TABLE IF EXISTS `po_styles`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `po_styles` (
  `style_id` bigint NOT NULL AUTO_INCREMENT,
  `po_id` bigint NOT NULL,
  `style_no` varchar(60) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `description` varchar(255) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `unit_price` decimal(12,2) NOT NULL,
  PRIMARY KEY (`style_id`),
  UNIQUE KEY `po_id` (`po_id`,`style_no`),
  CONSTRAINT `po_styles_ibfk_1` FOREIGN KEY (`po_id`) REFERENCES `purchase_orders` (`po_id`) ON DELETE CASCADE,
  CONSTRAINT `po_styles_chk_1` CHECK ((`unit_price` >= 0))
) ENGINE=InnoDB AUTO_INCREMENT=57 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `po_styles`
--

LOCK TABLES `po_styles` WRITE;
/*!40000 ALTER TABLE `po_styles` DISABLE KEYS */;
INSERT INTO `po_styles` VALUES (42,42,'ST-0068','Plain Polo Charcoal - Polo, 100% Cotton',379.50),(43,43,'ST-0070','Classic Crew Tee - T-Shirt, 100% Cotton',248.46),(44,44,'ST-0071','Harbour Polo - Polo, 100% Cotton',428.43),(45,45,'ST-0072','Oxford Office Shirt - Shirt, Cotton-Poly Blend',468.66),(46,46,'ST-0073','Winter Fleece Hoodie - Hoodie, Fleece',888.35),(47,47,'ST-0074','Denim Work Jacket - Jacket, 100% Cotton',1110.02),(48,48,'ST-0075','Everyday Chino Pant - Pant, 100% Cotton',588.06),(49,49,'ST-0076','Crewneck Sweatshirt - Sweatshirt, Fleece',739.65),(50,50,'ST-0077','Sport Jersey Tee - T-Shirt, Polyester',247.00),(51,51,'ST-0078','Cargo Shorts - Shorts, 100% Cotton',380.77),(52,52,'ST-0079','Club Polo - Polo, Cotton-Poly Blend',414.24),(53,53,'ST-0080','Pocket Tee - T-Shirt, 100% Cotton',270.34),(54,54,'ST-0081','Rain Jacket - Jacket, Polyester',946.54),(55,55,'ST-0082','Linen Look Shirt - Shirt, 100% Cotton',505.01),(56,56,'ST-0083','Basic Shorts - Shorts, 100% Cotton',395.41);
/*!40000 ALTER TABLE `po_styles` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `pricing_rules`
--

DROP TABLE IF EXISTS `pricing_rules`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `pricing_rules` (
  `rule_id` bigint NOT NULL AUTO_INCREMENT,
  `grade_code` varchar(2) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `market` enum('EXPORT','LOCAL') CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `price_percent` decimal(6,2) NOT NULL,
  PRIMARY KEY (`rule_id`),
  UNIQUE KEY `grade_code` (`grade_code`),
  CONSTRAINT `pricing_rules_ibfk_1` FOREIGN KEY (`grade_code`) REFERENCES `grades` (`grade_code`),
  CONSTRAINT `pricing_rules_chk_1` CHECK ((`price_percent` between 0 and 100))
) ENGINE=InnoDB AUTO_INCREMENT=5 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `pricing_rules`
--

LOCK TABLES `pricing_rules` WRITE;
/*!40000 ALTER TABLE `pricing_rules` DISABLE KEYS */;
INSERT INTO `pricing_rules` VALUES (1,'A1','EXPORT',100.00),(2,'A2','LOCAL',80.00),(3,'B','LOCAL',60.00),(4,'C','LOCAL',40.00);
/*!40000 ALTER TABLE `pricing_rules` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `procurement_items`
--

DROP TABLE IF EXISTS `procurement_items`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `procurement_items` (
  `proc_item_id` bigint NOT NULL AUTO_INCREMENT,
  `procurement_id` bigint NOT NULL,
  `material_id` bigint NOT NULL,
  `quantity` decimal(14,3) NOT NULL,
  `unit_price` decimal(12,2) NOT NULL,
  PRIMARY KEY (`proc_item_id`),
  UNIQUE KEY `procurement_id` (`procurement_id`,`material_id`),
  KEY `material_id` (`material_id`),
  CONSTRAINT `procurement_items_ibfk_1` FOREIGN KEY (`procurement_id`) REFERENCES `procurements` (`procurement_id`) ON DELETE CASCADE,
  CONSTRAINT `procurement_items_ibfk_2` FOREIGN KEY (`material_id`) REFERENCES `materials` (`material_id`),
  CONSTRAINT `procurement_items_chk_1` CHECK ((`quantity` > 0)),
  CONSTRAINT `procurement_items_chk_2` CHECK ((`unit_price` >= 0))
) ENGINE=InnoDB AUTO_INCREMENT=32 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `procurement_items`
--

LOCK TABLES `procurement_items` WRITE;
/*!40000 ALTER TABLE `procurement_items` DISABLE KEYS */;
INSERT INTO `procurement_items` VALUES (1,1,1,840.000,520.00),(2,1,2,720.000,580.00),(3,1,3,360.000,640.00),(4,1,4,300.000,560.00),(5,2,5,540.000,260.00),(6,2,6,780.000,180.00),(7,3,7,252.000,95.00),(8,3,8,4200.000,0.80),(9,3,9,900.000,12.00),(10,3,10,4800.000,1.50),(11,3,11,4800.000,0.60),(12,3,12,4800.000,1.20),(13,4,13,4800.000,2.50),(14,4,14,420.000,85.00),(15,5,1,700.000,520.00),(16,5,2,600.000,580.00),(17,6,6,650.000,180.00),(18,7,7,210.000,95.00),(19,7,8,3500.000,0.80),(20,7,9,750.000,12.00),(21,7,10,4000.000,1.50),(22,7,11,4000.000,0.60),(23,7,12,4000.000,1.20),(24,8,13,4000.000,2.50),(25,8,14,350.000,85.00),(26,9,1,400.000,520.00),(27,10,7,120.000,95.00),(28,10,10,3000.000,1.50),(29,10,11,3000.000,0.60),(30,11,2,350.000,580.00),(31,12,13,2500.000,2.50);
/*!40000 ALTER TABLE `procurement_items` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `procurements`
--

DROP TABLE IF EXISTS `procurements`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `procurements` (
  `procurement_id` bigint NOT NULL AUTO_INCREMENT,
  `po_id` bigint DEFAULT NULL,
  `supplier_id` bigint NOT NULL,
  `order_date` date NOT NULL,
  `expected_date` date DEFAULT NULL,
  `received_date` date DEFAULT NULL,
  `status` enum('Ordered','Received','Cancelled') CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL DEFAULT 'Ordered',
  `note` varchar(255) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `created_by` bigint NOT NULL,
  `received_by` bigint DEFAULT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`procurement_id`),
  KEY `po_id` (`po_id`),
  KEY `supplier_id` (`supplier_id`),
  KEY `created_by` (`created_by`),
  KEY `received_by` (`received_by`),
  CONSTRAINT `procurements_ibfk_1` FOREIGN KEY (`po_id`) REFERENCES `purchase_orders` (`po_id`),
  CONSTRAINT `procurements_ibfk_2` FOREIGN KEY (`supplier_id`) REFERENCES `suppliers` (`supplier_id`),
  CONSTRAINT `procurements_ibfk_3` FOREIGN KEY (`created_by`) REFERENCES `users` (`user_id`),
  CONSTRAINT `procurements_ibfk_4` FOREIGN KEY (`received_by`) REFERENCES `users` (`user_id`),
  CONSTRAINT `procurements_chk_1` CHECK (((`received_date` is null) or (`received_date` >= `order_date`)))
) ENGINE=InnoDB AUTO_INCREMENT=13 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `procurements`
--

LOCK TABLES `procurements` WRITE;
/*!40000 ALTER TABLE `procurements` DISABLE KEYS */;
INSERT INTO `procurements` VALUES (1,NULL,1,'2026-09-23',NULL,'2026-09-27','Received','Opening stock for the season',94,94,'2026-09-23 03:53:00'),(2,NULL,2,'2026-09-23',NULL,'2026-09-27','Received','Opening stock for the season',94,94,'2026-09-23 08:46:00'),(3,NULL,3,'2026-09-23',NULL,'2026-09-27','Received','Opening stock for the season',94,94,'2026-09-23 06:50:00'),(4,NULL,4,'2026-09-23',NULL,'2026-09-27','Received','Opening stock for the season',94,94,'2026-09-23 06:07:00'),(5,NULL,1,'2026-10-29',NULL,'2026-11-02','Received','Top-up for November orders',94,94,'2026-10-29 04:14:00'),(6,NULL,2,'2026-10-29',NULL,'2026-11-02','Received','Top-up for November orders',94,94,'2026-10-29 03:43:00'),(7,NULL,3,'2026-10-29',NULL,'2026-11-02','Received','Top-up for November orders',94,94,'2026-10-29 06:29:00'),(8,NULL,4,'2026-10-29',NULL,'2026-11-02','Received','Top-up for November orders',94,94,'2026-10-29 03:24:00'),(9,NULL,1,'2026-11-26','2026-12-05',NULL,'Ordered','For the Club Polo and Pocket Tee',94,NULL,'2026-11-26 05:06:00'),(10,NULL,3,'2026-11-26','2026-12-05',NULL,'Ordered','For the Club Polo and Pocket Tee',94,NULL,'2026-11-26 08:57:00'),(11,NULL,1,'2026-11-23','2026-12-07',NULL,'Ordered','Polo fabric for December',94,NULL,'2026-11-23 10:18:00'),(12,NULL,4,'2026-11-23','2026-11-30',NULL,'Ordered','Polo fabric for December',94,NULL,'2026-11-23 03:30:00');
/*!40000 ALTER TABLE `procurements` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `production_lines`
--

DROP TABLE IF EXISTS `production_lines`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `production_lines` (
  `line_id` bigint NOT NULL AUTO_INCREMENT,
  `line_no` varchar(40) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `is_active` tinyint(1) NOT NULL DEFAULT '1',
  PRIMARY KEY (`line_id`),
  UNIQUE KEY `line_no` (`line_no`)
) ENGINE=InnoDB AUTO_INCREMENT=4 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `production_lines`
--

LOCK TABLES `production_lines` WRITE;
/*!40000 ALTER TABLE `production_lines` DISABLE KEYS */;
INSERT INTO `production_lines` VALUES (1,'Line 1',1),(2,'Line 2',1),(3,'Line 3',1);
/*!40000 ALTER TABLE `production_lines` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `production_plans`
--

DROP TABLE IF EXISTS `production_plans`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `production_plans` (
  `plan_id` bigint NOT NULL AUTO_INCREMENT,
  `style_id` bigint NOT NULL,
  `line_id` bigint NOT NULL,
  `start_date` date NOT NULL,
  `deadline` date NOT NULL,
  PRIMARY KEY (`plan_id`),
  UNIQUE KEY `style_id` (`style_id`),
  KEY `line_id` (`line_id`),
  KEY `idx_plan_deadline` (`deadline`),
  CONSTRAINT `production_plans_ibfk_1` FOREIGN KEY (`style_id`) REFERENCES `po_styles` (`style_id`),
  CONSTRAINT `production_plans_ibfk_2` FOREIGN KEY (`line_id`) REFERENCES `production_lines` (`line_id`),
  CONSTRAINT `production_plans_chk_1` CHECK ((`deadline` >= `start_date`))
) ENGINE=InnoDB AUTO_INCREMENT=16 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `production_plans`
--

LOCK TABLES `production_plans` WRITE;
/*!40000 ALTER TABLE `production_plans` DISABLE KEYS */;
INSERT INTO `production_plans` VALUES (6,42,1,'2026-11-28','2026-11-30'),(7,43,2,'2026-10-05','2026-10-17'),(8,44,3,'2026-10-13','2026-10-25'),(9,45,1,'2026-10-17','2026-10-29'),(10,46,2,'2026-10-27','2026-11-08'),(11,47,3,'2026-11-08','2026-11-20'),(12,48,1,'2026-11-13','2026-11-25'),(13,49,2,'2026-11-19','2026-12-01'),(14,50,3,'2026-11-23','2026-12-05'),(15,51,1,'2026-11-27','2026-12-09');
/*!40000 ALTER TABLE `production_plans` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `production_records`
--

DROP TABLE IF EXISTS `production_records`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `production_records` (
  `record_id` bigint NOT NULL AUTO_INCREMENT,
  `plan_id` bigint NOT NULL,
  `stage` enum('Cutting','Sewing','Finishing') CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `qty_done` int NOT NULL,
  `record_date` date NOT NULL,
  `recorded_by` bigint NOT NULL,
  PRIMARY KEY (`record_id`),
  KEY `recorded_by` (`recorded_by`),
  KEY `idx_prodrec_plan_stage` (`plan_id`,`stage`,`record_date`),
  CONSTRAINT `production_records_ibfk_1` FOREIGN KEY (`plan_id`) REFERENCES `production_plans` (`plan_id`),
  CONSTRAINT `production_records_ibfk_2` FOREIGN KEY (`recorded_by`) REFERENCES `users` (`user_id`),
  CONSTRAINT `production_records_chk_1` CHECK ((`qty_done` > 0))
) ENGINE=InnoDB AUTO_INCREMENT=81 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `production_records`
--

LOCK TABLES `production_records` WRITE;
/*!40000 ALTER TABLE `production_records` DISABLE KEYS */;
INSERT INTO `production_records` VALUES (12,6,'Cutting',300,'2026-11-28',90),(13,6,'Sewing',300,'2026-11-28',90),(14,6,'Finishing',300,'2026-11-28',90),(15,7,'Cutting',213,'2026-10-06',90),(16,7,'Cutting',214,'2026-10-07',90),(17,7,'Sewing',142,'2026-10-07',90),(18,7,'Sewing',142,'2026-10-08',90),(19,7,'Sewing',143,'2026-10-09',90),(20,7,'Finishing',142,'2026-10-09',90),(21,7,'Finishing',142,'2026-10-10',90),(22,7,'Finishing',143,'2026-10-11',90),(23,8,'Cutting',157,'2026-10-14',90),(24,8,'Cutting',158,'2026-10-15',90),(25,8,'Sewing',105,'2026-10-15',90),(26,8,'Sewing',105,'2026-10-16',90),(27,8,'Sewing',105,'2026-10-17',90),(28,8,'Finishing',105,'2026-10-17',90),(29,8,'Finishing',105,'2026-10-18',90),(30,8,'Finishing',105,'2026-10-19',90),(31,9,'Cutting',127,'2026-10-18',90),(32,9,'Cutting',128,'2026-10-19',90),(33,9,'Sewing',85,'2026-10-19',90),(34,9,'Sewing',85,'2026-10-20',90),(35,9,'Sewing',85,'2026-10-21',90),(36,9,'Finishing',85,'2026-10-21',90),(37,9,'Finishing',85,'2026-10-22',90),(38,9,'Finishing',85,'2026-10-23',90),(39,10,'Cutting',142,'2026-10-28',90),(40,10,'Cutting',143,'2026-10-29',90),(41,10,'Sewing',95,'2026-10-29',90),(42,10,'Sewing',95,'2026-10-30',90),(43,10,'Sewing',95,'2026-10-31',90),(44,10,'Finishing',95,'2026-10-31',90),(45,10,'Finishing',95,'2026-11-01',90),(46,10,'Finishing',95,'2026-11-02',90),(47,11,'Cutting',82,'2026-11-09',90),(48,11,'Cutting',83,'2026-11-10',90),(49,11,'Sewing',55,'2026-11-10',90),(50,11,'Sewing',55,'2026-11-11',90),(51,11,'Sewing',55,'2026-11-12',90),(52,11,'Finishing',55,'2026-11-12',90),(53,11,'Finishing',55,'2026-11-13',90),(54,11,'Finishing',55,'2026-11-14',90),(55,12,'Cutting',127,'2026-11-14',90),(56,12,'Cutting',128,'2026-11-15',90),(57,12,'Sewing',85,'2026-11-15',90),(58,12,'Sewing',85,'2026-11-16',90),(59,12,'Sewing',85,'2026-11-17',90),(60,12,'Finishing',85,'2026-11-17',90),(61,12,'Finishing',85,'2026-11-18',90),(62,12,'Finishing',85,'2026-11-19',90),(63,13,'Cutting',142,'2026-11-20',90),(64,13,'Cutting',143,'2026-11-21',90),(65,13,'Sewing',85,'2026-11-21',90),(66,13,'Sewing',85,'2026-11-22',90),(67,13,'Sewing',86,'2026-11-23',90),(68,13,'Finishing',71,'2026-11-23',90),(69,13,'Finishing',71,'2026-11-24',90),(70,13,'Finishing',71,'2026-11-25',90),(71,14,'Cutting',157,'2026-11-24',90),(72,14,'Cutting',158,'2026-11-25',90),(73,14,'Sewing',57,'2026-11-25',90),(74,14,'Sewing',57,'2026-11-26',90),(75,14,'Sewing',59,'2026-11-27',90),(76,14,'Finishing',26,'2026-11-27',90),(77,14,'Finishing',26,'2026-11-28',90),(78,14,'Finishing',26,'2026-11-29',90),(79,15,'Cutting',39,'2026-11-28',90),(80,15,'Cutting',39,'2026-11-29',90);
/*!40000 ALTER TABLE `production_records` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `purchase_orders`
--

DROP TABLE IF EXISTS `purchase_orders`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `purchase_orders` (
  `po_id` bigint NOT NULL AUTO_INCREMENT,
  `buyer_id` bigint NOT NULL,
  `inquiry_id` bigint DEFAULT NULL,
  `quotation_id` bigint DEFAULT NULL,
  `po_number` varchar(60) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `lc_number` varchar(60) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `order_date` date NOT NULL,
  `delivery_date` date DEFAULT NULL,
  `currency` enum('USD','EUR','BDT') CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL DEFAULT 'USD',
  `total_amount` decimal(14,2) NOT NULL DEFAULT '0.00',
  `status` enum('Inquiry','Confirmed','Sampling','In Production','Inspected','Shipped','Closed','Cancelled') CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL DEFAULT 'Inquiry',
  `cancel_reason` varchar(255) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `cancelled_at` datetime DEFAULT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  `updated_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
  PRIMARY KEY (`po_id`),
  UNIQUE KEY `po_number` (`po_number`),
  UNIQUE KEY `inquiry_id` (`inquiry_id`),
  UNIQUE KEY `quotation_id` (`quotation_id`),
  KEY `idx_po_status` (`status`),
  KEY `idx_po_buyer` (`buyer_id`),
  KEY `idx_po_delivery` (`delivery_date`,`status`),
  CONSTRAINT `purchase_orders_ibfk_1` FOREIGN KEY (`buyer_id`) REFERENCES `buyers` (`buyer_id`),
  CONSTRAINT `purchase_orders_ibfk_2` FOREIGN KEY (`inquiry_id`) REFERENCES `inquiries` (`inquiry_id`),
  CONSTRAINT `purchase_orders_ibfk_3` FOREIGN KEY (`quotation_id`) REFERENCES `quotations` (`quotation_id`),
  CONSTRAINT `purchase_orders_chk_1` CHECK ((`total_amount` >= 0)),
  CONSTRAINT `purchase_orders_chk_2` CHECK (((`delivery_date` is null) or (`delivery_date` >= `order_date`)))
) ENGINE=InnoDB AUTO_INCREMENT=57 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `purchase_orders`
--

LOCK TABLES `purchase_orders` WRITE;
/*!40000 ALTER TABLE `purchase_orders` DISABLE KEYS */;
INSERT INTO `purchase_orders` VALUES (42,39,68,23,'PO-2026-0068',NULL,'2026-11-27','2026-12-31','BDT',113850.00,'Closed',NULL,NULL,'2026-11-27 17:42:42','2026-11-27 18:29:38'),(43,39,70,25,'PO-2026-0070',NULL,'2026-09-29','2026-11-13','BDT',99384.00,'Closed',NULL,NULL,'2026-09-29 06:04:00','2026-12-01 19:43:49'),(44,39,71,26,'PO-2026-0071',NULL,'2026-10-07','2026-11-21','BDT',124244.70,'Closed',NULL,NULL,'2026-10-07 03:55:00','2026-12-01 19:43:55'),(45,39,72,27,'PO-2026-0072',NULL,'2026-10-11','2026-11-25','BDT',107791.80,'Shipped',NULL,NULL,'2026-10-11 04:29:00','2026-12-01 19:44:00'),(46,39,73,28,'PO-2026-0073',NULL,'2026-10-21','2026-12-05','BDT',230971.00,'Shipped',NULL,NULL,'2026-10-21 08:31:00','2026-12-01 19:44:04'),(47,39,74,29,'PO-2026-0074',NULL,'2026-11-02','2026-12-17','BDT',155402.80,'Inspected',NULL,NULL,'2026-11-02 04:28:00','2026-12-01 19:44:09'),(48,39,75,30,'PO-2026-0075',NULL,'2026-11-07','2026-12-22','BDT',135253.80,'Inspected',NULL,NULL,'2026-11-07 05:22:00','2026-12-01 19:44:13'),(49,39,76,31,'PO-2026-0076',NULL,'2026-11-13','2026-12-28','BDT',192309.00,'In Production',NULL,NULL,'2026-11-13 06:29:00','2026-12-01 19:44:15'),(50,39,77,32,'PO-2026-0077',NULL,'2026-11-17','2027-01-01','BDT',71630.00,'In Production',NULL,NULL,'2026-11-17 11:37:00','2026-12-01 19:44:18'),(51,39,78,33,'PO-2026-0078',NULL,'2026-11-21','2027-01-05','BDT',64730.90,'In Production',NULL,NULL,'2026-11-21 08:03:00','2026-12-01 19:44:21'),(52,39,79,34,'PO-2026-0079',NULL,'2026-11-24','2027-01-08','BDT',82848.00,'Sampling',NULL,NULL,'2026-11-24 04:15:00','2026-12-01 19:44:23'),(53,39,80,35,'PO-2026-0080',NULL,'2026-11-27','2027-01-11','BDT',43254.40,'Sampling',NULL,NULL,'2026-11-27 09:04:00','2026-12-01 19:44:24'),(54,39,81,36,'PO-2026-0081',NULL,'2026-11-29','2027-01-13','BDT',123050.20,'Confirmed',NULL,NULL,'2026-11-29 03:14:00','2026-12-01 19:44:25'),(55,39,82,37,'PO-2026-0082',NULL,'2026-11-30','2027-01-14','BDT',80801.60,'Confirmed',NULL,NULL,'2026-11-30 03:16:00','2026-12-01 19:44:26'),(56,39,83,38,'PO-2026-0083',NULL,'2026-11-11','2026-12-26','BDT',79082.00,'Cancelled','The buyer\'s spring range was dropped by their customer.','2026-11-15 16:22:00','2026-11-11 11:03:00','2026-12-01 19:44:27');
/*!40000 ALTER TABLE `purchase_orders` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `quotations`
--

DROP TABLE IF EXISTS `quotations`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `quotations` (
  `quotation_id` bigint NOT NULL AUTO_INCREMENT,
  `inquiry_id` bigint NOT NULL,
  `cost_id` bigint DEFAULT NULL,
  `price` decimal(12,2) NOT NULL,
  `valid_until` datetime DEFAULT NULL,
  `status` enum('Draft','Sent','Accepted','Rejected','Expired') CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL DEFAULT 'Draft',
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`quotation_id`),
  KEY `inquiry_id` (`inquiry_id`),
  KEY `cost_id` (`cost_id`),
  CONSTRAINT `quotations_ibfk_1` FOREIGN KEY (`inquiry_id`) REFERENCES `inquiries` (`inquiry_id`),
  CONSTRAINT `quotations_ibfk_2` FOREIGN KEY (`cost_id`) REFERENCES `cost_sheets` (`cost_id`),
  CONSTRAINT `quotations_chk_1` CHECK ((`price` >= 0))
) ENGINE=InnoDB AUTO_INCREMENT=41 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `quotations`
--

LOCK TABLES `quotations` WRITE;
/*!40000 ALTER TABLE `quotations` DISABLE KEYS */;
INSERT INTO `quotations` VALUES (23,68,23,379.50,'2026-12-11 00:00:00','Accepted','2026-11-27 17:39:25'),(24,69,24,753.83,'2026-12-03 00:58:02','Sent','2026-12-01 18:58:02'),(25,70,25,248.46,'2026-09-29 09:24:00','Accepted','2026-09-28 03:24:00'),(26,71,26,428.43,'2026-10-07 13:46:00','Accepted','2026-10-06 07:46:00'),(27,72,27,468.66,'2026-10-11 13:45:00','Accepted','2026-10-10 07:45:00'),(28,73,28,888.35,'2026-10-21 15:54:00','Accepted','2026-10-20 09:54:00'),(29,74,29,1110.02,'2026-11-02 17:41:00','Accepted','2026-11-01 11:41:00'),(30,75,30,588.06,'2026-11-07 09:24:00','Accepted','2026-11-06 03:24:00'),(31,76,31,739.65,'2026-11-13 13:23:00','Accepted','2026-11-12 07:23:00'),(32,77,32,247.00,'2026-11-17 09:14:00','Accepted','2026-11-16 03:14:00'),(33,78,33,380.77,'2026-11-21 12:34:00','Accepted','2026-11-20 06:34:00'),(34,79,34,414.24,'2026-11-24 11:32:00','Accepted','2026-11-23 05:32:00'),(35,80,35,270.34,'2026-11-27 10:37:00','Accepted','2026-11-26 04:37:00'),(36,81,36,946.54,'2026-11-29 10:42:00','Accepted','2026-11-28 04:42:00'),(37,82,37,505.01,'2026-11-30 14:00:00','Accepted','2026-11-29 08:00:00'),(38,83,38,395.41,'2026-11-11 17:55:00','Accepted','2026-11-10 11:55:00'),(39,87,39,395.20,'2026-12-03 01:44:28','Sent','2026-12-01 19:39:28'),(40,88,40,247.46,'2026-11-25 13:40:00','Rejected','2026-11-24 07:40:00');
/*!40000 ALTER TABLE `quotations` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `roles`
--

DROP TABLE IF EXISTS `roles`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `roles` (
  `role_id` int NOT NULL AUTO_INCREMENT,
  `name` varchar(40) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  PRIMARY KEY (`role_id`),
  UNIQUE KEY `name` (`name`)
) ENGINE=InnoDB AUTO_INCREMENT=8 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `roles`
--

LOCK TABLES `roles` WRITE;
/*!40000 ALTER TABLE `roles` DISABLE KEYS */;
INSERT INTO `roles` VALUES (6,'Admin'),(1,'Buyer'),(5,'Customer'),(2,'Merchandiser'),(7,'Production Manager'),(4,'QC Inspector'),(3,'Store Officer');
/*!40000 ALTER TABLE `roles` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `samples`
--

DROP TABLE IF EXISTS `samples`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `samples` (
  `sample_id` bigint NOT NULL AUTO_INCREMENT,
  `style_id` bigint NOT NULL,
  `sample_type` varchar(60) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `note` varchar(255) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `status` enum('Pending','Submitted','Approved','Rejected') CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL DEFAULT 'Pending',
  `remarks` varchar(255) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `submitted_on` date DEFAULT NULL,
  `tracking_no` varchar(60) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `approved_on` date DEFAULT NULL,
  `rejected_on` date DEFAULT NULL,
  `decided_by` bigint DEFAULT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`sample_id`),
  KEY `style_id` (`style_id`),
  KEY `decided_by` (`decided_by`),
  CONSTRAINT `samples_ibfk_1` FOREIGN KEY (`style_id`) REFERENCES `po_styles` (`style_id`) ON DELETE CASCADE,
  CONSTRAINT `samples_ibfk_2` FOREIGN KEY (`decided_by`) REFERENCES `users` (`user_id`)
) ENGINE=InnoDB AUTO_INCREMENT=27 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `samples`
--

LOCK TABLES `samples` WRITE;
/*!40000 ALTER TABLE `samples` DISABLE KEYS */;
INSERT INTO `samples` VALUES (14,42,'Pre-production sample',NULL,'Approved','All Ok, start the production.','2026-11-27',NULL,'2026-11-27',NULL,86,'2026-11-27 17:47:03'),(15,43,'Fit sample','Size M, with the print','Approved','Fit and colour are fine. Go ahead.','2026-10-02','DHL 7623551','2026-10-04',NULL,86,'2026-09-30 03:03:00'),(16,44,'Fit sample','Size M, with the print','Approved','Fit and colour are fine. Go ahead.','2026-10-10','DHL 4854803','2026-10-12',NULL,86,'2026-10-08 06:23:00'),(17,45,'Fit sample','Size M, with the print','Approved','Fit and colour are fine. Go ahead.','2026-10-14','DHL 5172361','2026-10-16',NULL,86,'2026-10-12 05:54:00'),(18,46,'Fit sample','Size M, with the print','Approved','Fit and colour are fine. Go ahead.','2026-10-24','DHL 3328145','2026-10-26',NULL,86,'2026-10-22 03:50:00'),(19,47,'Fit sample','Size M, with the print','Approved','Fit and colour are fine. Go ahead.','2026-11-05','DHL 7978686','2026-11-07',NULL,86,'2026-11-03 11:48:00'),(20,48,'Fit sample','Size M, with the print','Approved','Fit and colour are fine. Go ahead.','2026-11-10','DHL 7345762','2026-11-12',NULL,86,'2026-11-08 04:37:00'),(21,49,'Fit sample','Size M, with the print','Approved','Fit and colour are fine. Go ahead.','2026-11-16','DHL 6863256','2026-11-18',NULL,86,'2026-11-14 07:36:00'),(22,50,'Fit sample','Size M, with the print','Approved','Fit and colour are fine. Go ahead.','2026-11-20','DHL 7249332','2026-11-22',NULL,86,'2026-11-18 05:40:00'),(23,51,'Fit sample','Size M, with the print','Approved','Fit and colour are fine. Go ahead.','2026-11-24','DHL 3897334','2026-11-26',NULL,86,'2026-11-22 07:37:00'),(24,52,'Fit sample','Size M, with the print','Submitted',NULL,'2026-11-27','DHL 6424127',NULL,NULL,NULL,'2026-11-25 10:51:00'),(25,53,'Fit sample','Size M, with the print','Pending',NULL,NULL,NULL,NULL,NULL,NULL,'2026-11-28 07:38:00'),(26,56,'Fit sample','Size M, with the print','Pending',NULL,NULL,NULL,NULL,NULL,NULL,'2026-11-12 05:11:00');
/*!40000 ALTER TABLE `samples` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `sessions`
--

DROP TABLE IF EXISTS `sessions`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `sessions` (
  `session_id` bigint NOT NULL AUTO_INCREMENT,
  `user_id` bigint NOT NULL,
  `token_hash` char(64) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  `expires_at` datetime NOT NULL,
  PRIMARY KEY (`session_id`),
  UNIQUE KEY `token_hash` (`token_hash`),
  KEY `user_id` (`user_id`),
  CONSTRAINT `sessions_ibfk_1` FOREIGN KEY (`user_id`) REFERENCES `users` (`user_id`) ON DELETE CASCADE
) ENGINE=InnoDB AUTO_INCREMENT=239 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `sessions`
--

LOCK TABLES `sessions` WRITE;
/*!40000 ALTER TABLE `sessions` DISABLE KEYS */;
/*!40000 ALTER TABLE `sessions` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `shipments`
--

DROP TABLE IF EXISTS `shipments`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `shipments` (
  `shipment_id` bigint NOT NULL AUTO_INCREMENT,
  `po_id` bigint NOT NULL,
  `ship_date` date DEFAULT NULL,
  `mode` enum('Sea','Air','Road') CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `carrier` varchar(100) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `tracking_no` varchar(80) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `destination` varchar(120) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `status` enum('Preparing','Shipped','Delivered') CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL DEFAULT 'Preparing',
  `delivered_date` date DEFAULT NULL,
  `created_by` bigint NOT NULL,
  `shipped_by` bigint DEFAULT NULL,
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`shipment_id`),
  UNIQUE KEY `po_id` (`po_id`),
  KEY `created_by` (`created_by`),
  KEY `shipped_by` (`shipped_by`),
  CONSTRAINT `shipments_ibfk_1` FOREIGN KEY (`po_id`) REFERENCES `purchase_orders` (`po_id`),
  CONSTRAINT `shipments_ibfk_2` FOREIGN KEY (`created_by`) REFERENCES `users` (`user_id`),
  CONSTRAINT `shipments_ibfk_3` FOREIGN KEY (`shipped_by`) REFERENCES `users` (`user_id`)
) ENGINE=InnoDB AUTO_INCREMENT=7 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `shipments`
--

LOCK TABLES `shipments` WRITE;
/*!40000 ALTER TABLE `shipments` DISABLE KEYS */;
INSERT INTO `shipments` VALUES (1,42,'2026-11-28','Road','Ratul\'s Truck','Ak-47','India','Delivered','2026-11-28',87,87,'2026-11-27 18:18:31'),(2,43,'2026-10-15','Sea','Maersk Line','MAER 944509','Hamburg, Germany','Delivered','2026-10-27',87,87,'2026-10-14 09:45:00'),(3,44,'2026-10-23','Sea','MSC','MSC 912759','Rotterdam, Netherlands','Delivered','2026-11-04',87,87,'2026-10-22 09:03:00'),(4,45,'2026-10-27','Sea','MSC','MSC 818692','Rotterdam, Netherlands','Shipped',NULL,87,87,'2026-10-26 09:33:00'),(5,46,'2026-11-06','Sea','MSC','MSC 290949','Rotterdam, Netherlands','Shipped',NULL,87,87,'2026-11-05 09:58:00'),(6,47,NULL,NULL,NULL,NULL,'Bangladesh','Preparing',NULL,87,NULL,'2026-11-17 09:50:00');
/*!40000 ALTER TABLE `shipments` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `stock_transactions`
--

DROP TABLE IF EXISTS `stock_transactions`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `stock_transactions` (
  `txn_id` bigint NOT NULL AUTO_INCREMENT,
  `material_id` bigint NOT NULL,
  `po_id` bigint DEFAULT NULL,
  `user_id` bigint NOT NULL,
  `txn_type` enum('IN','OUT') CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `quantity` decimal(14,3) NOT NULL,
  `note` varchar(255) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `txn_date` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`txn_id`),
  KEY `po_id` (`po_id`),
  KEY `user_id` (`user_id`),
  KEY `idx_stock_material_date` (`material_id`,`txn_date`),
  CONSTRAINT `stock_transactions_ibfk_1` FOREIGN KEY (`material_id`) REFERENCES `materials` (`material_id`),
  CONSTRAINT `stock_transactions_ibfk_2` FOREIGN KEY (`po_id`) REFERENCES `purchase_orders` (`po_id`),
  CONSTRAINT `stock_transactions_ibfk_3` FOREIGN KEY (`user_id`) REFERENCES `users` (`user_id`),
  CONSTRAINT `stock_transactions_chk_1` CHECK ((`quantity` > 0))
) ENGINE=InnoDB AUTO_INCREMENT=105 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `stock_transactions`
--

LOCK TABLES `stock_transactions` WRITE;
/*!40000 ALTER TABLE `stock_transactions` DISABLE KEYS */;
INSERT INTO `stock_transactions` VALUES (1,5,NULL,94,'IN',10000.000,'Count correction','2026-11-27 17:58:32'),(2,4,NULL,94,'IN',10000.000,'Count correction','2026-11-27 17:58:47'),(3,3,NULL,94,'IN',10000.000,'Count correction','2026-11-27 17:58:55'),(4,5,42,94,'OUT',300.000,'Issued to PO-2026-0068','2026-11-27 18:02:18'),(5,1,NULL,94,'IN',840.000,'Purchase PUR-0001','2026-09-27 11:28:00'),(6,2,NULL,94,'IN',720.000,'Purchase PUR-0001','2026-09-27 11:28:00'),(7,3,NULL,94,'IN',360.000,'Purchase PUR-0001','2026-09-27 11:28:00'),(8,4,NULL,94,'IN',300.000,'Purchase PUR-0001','2026-09-27 11:28:00'),(9,5,NULL,94,'IN',540.000,'Purchase PUR-0002','2026-09-27 05:09:00'),(10,6,NULL,94,'IN',780.000,'Purchase PUR-0002','2026-09-27 05:09:00'),(11,7,NULL,94,'IN',252.000,'Purchase PUR-0003','2026-09-27 10:46:00'),(12,8,NULL,94,'IN',4200.000,'Purchase PUR-0003','2026-09-27 10:46:00'),(13,9,NULL,94,'IN',900.000,'Purchase PUR-0003','2026-09-27 10:46:00'),(14,10,NULL,94,'IN',4800.000,'Purchase PUR-0003','2026-09-27 10:46:00'),(15,11,NULL,94,'IN',4800.000,'Purchase PUR-0003','2026-09-27 10:46:00'),(16,12,NULL,94,'IN',4800.000,'Purchase PUR-0003','2026-09-27 10:46:00'),(17,13,NULL,94,'IN',4800.000,'Purchase PUR-0004','2026-09-27 05:11:00'),(18,14,NULL,94,'IN',420.000,'Purchase PUR-0004','2026-09-27 05:11:00'),(19,1,NULL,94,'IN',700.000,'Purchase PUR-0005','2026-11-02 06:03:00'),(20,2,NULL,94,'IN',600.000,'Purchase PUR-0005','2026-11-02 06:03:00'),(21,6,NULL,94,'IN',650.000,'Purchase PUR-0006','2026-11-02 05:07:00'),(22,7,NULL,94,'IN',210.000,'Purchase PUR-0007','2026-11-02 07:02:00'),(23,8,NULL,94,'IN',3500.000,'Purchase PUR-0007','2026-11-02 07:02:00'),(24,9,NULL,94,'IN',750.000,'Purchase PUR-0007','2026-11-02 07:02:00'),(25,10,NULL,94,'IN',4000.000,'Purchase PUR-0007','2026-11-02 07:02:00'),(26,11,NULL,94,'IN',4000.000,'Purchase PUR-0007','2026-11-02 07:02:00'),(27,12,NULL,94,'IN',4000.000,'Purchase PUR-0007','2026-11-02 07:02:00'),(28,13,NULL,94,'IN',4000.000,'Purchase PUR-0008','2026-11-02 06:41:00'),(29,14,NULL,94,'IN',350.000,'Purchase PUR-0008','2026-11-02 06:41:00'),(30,4,43,94,'OUT',8.967,'Given to PO-2026-0070','2026-10-05 08:11:00'),(31,1,43,94,'OUT',89.670,'Given to PO-2026-0070','2026-10-05 08:11:00'),(32,11,43,94,'OUT',436.000,'Given to PO-2026-0070','2026-10-05 08:11:00'),(33,12,43,94,'OUT',436.000,'Given to PO-2026-0070','2026-10-05 08:11:00'),(34,10,43,94,'OUT',436.000,'Given to PO-2026-0070','2026-10-05 08:11:00'),(35,7,43,94,'OUT',18.000,'Given to PO-2026-0070','2026-10-05 08:11:00'),(36,14,43,94,'OUT',11.000,'Given to PO-2026-0070','2026-10-05 08:11:00'),(37,13,43,94,'OUT',436.000,'Given to PO-2026-0070','2026-10-05 08:11:00'),(38,4,44,94,'OUT',9.923,'Given to PO-2026-0071','2026-10-13 08:16:00'),(39,2,44,94,'OUT',92.610,'Given to PO-2026-0071','2026-10-13 08:16:00'),(40,11,44,94,'OUT',322.000,'Given to PO-2026-0071','2026-10-13 08:16:00'),(41,12,44,94,'OUT',322.000,'Given to PO-2026-0071','2026-10-13 08:16:00'),(42,10,44,94,'OUT',322.000,'Given to PO-2026-0071','2026-10-13 08:16:00'),(43,7,44,94,'OUT',13.000,'Given to PO-2026-0071','2026-10-13 08:16:00'),(44,8,44,94,'OUT',974.000,'Given to PO-2026-0071','2026-10-13 08:16:00'),(45,14,44,94,'OUT',8.000,'Given to PO-2026-0071','2026-10-13 08:16:00'),(46,13,44,94,'OUT',322.000,'Given to PO-2026-0071','2026-10-13 08:16:00'),(47,6,45,94,'OUT',432.480,'Given to PO-2026-0072','2026-10-17 08:30:00'),(48,11,45,94,'OUT',261.000,'Given to PO-2026-0072','2026-10-17 08:30:00'),(49,12,45,94,'OUT',261.000,'Given to PO-2026-0072','2026-10-17 08:30:00'),(50,10,45,94,'OUT',261.000,'Given to PO-2026-0072','2026-10-17 08:30:00'),(51,7,45,94,'OUT',16.000,'Given to PO-2026-0072','2026-10-17 08:30:00'),(52,8,45,94,'OUT',2627.000,'Given to PO-2026-0072','2026-10-17 08:30:00'),(53,14,45,94,'OUT',7.000,'Given to PO-2026-0072','2026-10-17 08:30:00'),(54,13,45,94,'OUT',261.000,'Given to PO-2026-0072','2026-10-17 08:30:00'),(55,4,46,94,'OUT',14.963,'Given to PO-2026-0073','2026-10-27 08:33:00'),(56,3,46,94,'OUT',166.155,'Given to PO-2026-0073','2026-10-27 08:33:00'),(57,11,46,94,'OUT',291.000,'Given to PO-2026-0073','2026-10-27 08:33:00'),(58,12,46,94,'OUT',291.000,'Given to PO-2026-0073','2026-10-27 08:33:00'),(59,10,46,94,'OUT',291.000,'Given to PO-2026-0073','2026-10-27 08:33:00'),(60,7,46,94,'OUT',12.000,'Given to PO-2026-0073','2026-10-27 08:33:00'),(61,14,46,94,'OUT',15.000,'Given to PO-2026-0073','2026-10-27 08:33:00'),(62,13,46,94,'OUT',291.000,'Given to PO-2026-0073','2026-10-27 08:33:00'),(63,5,47,94,'OUT',314.820,'Given to PO-2026-0074','2026-11-08 08:47:00'),(64,11,47,94,'OUT',169.000,'Given to PO-2026-0074','2026-11-08 08:47:00'),(65,12,47,94,'OUT',169.000,'Given to PO-2026-0074','2026-11-08 08:47:00'),(66,10,47,94,'OUT',169.000,'Given to PO-2026-0074','2026-11-08 08:47:00'),(67,9,47,94,'OUT',169.000,'Given to PO-2026-0074','2026-11-08 08:47:00'),(68,7,47,94,'OUT',11.000,'Given to PO-2026-0074','2026-11-08 08:47:00'),(69,14,47,94,'OUT',9.000,'Given to PO-2026-0074','2026-11-08 08:47:00'),(70,13,47,94,'OUT',169.000,'Given to PO-2026-0074','2026-11-08 08:47:00'),(71,5,48,94,'OUT',351.390,'Given to PO-2026-0075','2026-11-13 08:39:00'),(72,11,48,94,'OUT',261.000,'Given to PO-2026-0075','2026-11-13 08:39:00'),(73,12,48,94,'OUT',261.000,'Given to PO-2026-0075','2026-11-13 08:39:00'),(74,10,48,94,'OUT',261.000,'Given to PO-2026-0075','2026-11-13 08:39:00'),(75,9,48,94,'OUT',261.000,'Given to PO-2026-0075','2026-11-13 08:39:00'),(76,7,48,94,'OUT',16.000,'Given to PO-2026-0075','2026-11-13 08:39:00'),(77,8,48,94,'OUT',263.000,'Given to PO-2026-0075','2026-11-13 08:39:00'),(78,14,48,94,'OUT',7.000,'Given to PO-2026-0075','2026-11-13 08:39:00'),(79,13,48,94,'OUT',261.000,'Given to PO-2026-0075','2026-11-13 08:39:00'),(80,4,49,94,'OUT',14.963,'Given to PO-2026-0076','2026-11-19 08:35:00'),(81,3,49,94,'OUT',135.945,'Given to PO-2026-0076','2026-11-19 08:35:00'),(82,11,49,94,'OUT',291.000,'Given to PO-2026-0076','2026-11-19 08:35:00'),(83,12,49,94,'OUT',291.000,'Given to PO-2026-0076','2026-11-19 08:35:00'),(84,10,49,94,'OUT',291.000,'Given to PO-2026-0076','2026-11-19 08:35:00'),(85,7,49,94,'OUT',12.000,'Given to PO-2026-0076','2026-11-19 08:35:00'),(86,14,49,94,'OUT',15.000,'Given to PO-2026-0076','2026-11-19 08:35:00'),(87,13,49,94,'OUT',291.000,'Given to PO-2026-0076','2026-11-19 08:35:00'),(88,4,50,94,'OUT',6.615,'Given to PO-2026-0077','2026-11-23 08:26:00'),(89,1,50,94,'OUT',66.150,'Given to PO-2026-0077','2026-11-23 08:26:00'),(90,11,50,94,'OUT',322.000,'Given to PO-2026-0077','2026-11-23 08:26:00'),(91,12,50,94,'OUT',322.000,'Given to PO-2026-0077','2026-11-23 08:26:00'),(92,10,50,94,'OUT',322.000,'Given to PO-2026-0077','2026-11-23 08:26:00'),(93,7,50,94,'OUT',13.000,'Given to PO-2026-0077','2026-11-23 08:26:00'),(94,14,50,94,'OUT',8.000,'Given to PO-2026-0077','2026-11-23 08:26:00'),(95,13,50,94,'OUT',322.000,'Given to PO-2026-0077','2026-11-23 08:26:00'),(96,5,51,94,'OUT',165.360,'Given to PO-2026-0078','2026-11-27 08:13:00'),(97,11,51,94,'OUT',199.000,'Given to PO-2026-0078','2026-11-27 08:13:00'),(98,12,51,94,'OUT',199.000,'Given to PO-2026-0078','2026-11-27 08:13:00'),(99,10,51,94,'OUT',199.000,'Given to PO-2026-0078','2026-11-27 08:13:00'),(100,9,51,94,'OUT',199.000,'Given to PO-2026-0078','2026-11-27 08:13:00'),(101,7,51,94,'OUT',13.000,'Given to PO-2026-0078','2026-11-27 08:13:00'),(102,8,51,94,'OUT',201.000,'Given to PO-2026-0078','2026-11-27 08:13:00'),(103,14,51,94,'OUT',5.000,'Given to PO-2026-0078','2026-11-27 08:13:00'),(104,13,51,94,'OUT',199.000,'Given to PO-2026-0078','2026-11-27 08:13:00');
/*!40000 ALTER TABLE `stock_transactions` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `store_stock`
--

DROP TABLE IF EXISTS `store_stock`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `store_stock` (
  `material_id` bigint NOT NULL,
  `qty_on_hand` decimal(14,3) NOT NULL DEFAULT '0.000',
  `reorder_level` decimal(14,3) NOT NULL DEFAULT '0.000',
  `updated_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
  PRIMARY KEY (`material_id`),
  CONSTRAINT `store_stock_ibfk_1` FOREIGN KEY (`material_id`) REFERENCES `materials` (`material_id`),
  CONSTRAINT `store_stock_chk_1` CHECK ((`qty_on_hand` >= 0)),
  CONSTRAINT `store_stock_chk_2` CHECK ((`reorder_level` >= 0))
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `store_stock`
--

LOCK TABLES `store_stock` WRITE;
/*!40000 ALTER TABLE `store_stock` DISABLE KEYS */;
INSERT INTO `store_stock` VALUES (1,1384.180,150.000,'2026-12-01 19:44:19'),(2,1227.390,150.000,'2026-12-01 19:43:51'),(3,10057.900,150.000,'2026-12-01 19:44:15'),(4,10244.569,150.000,'2026-12-01 19:44:19'),(5,9408.430,300.000,'2026-12-01 19:44:22'),(6,997.520,300.000,'2026-12-01 19:43:57'),(7,338.000,100.000,'2026-12-01 19:44:22'),(8,3635.000,2000.000,'2026-12-01 19:44:22'),(9,1021.000,200.000,'2026-12-01 19:44:22'),(10,6248.000,2000.000,'2026-12-01 19:44:22'),(11,6248.000,2000.000,'2026-12-01 19:44:22'),(12,6248.000,2000.000,'2026-12-01 19:44:22'),(13,6248.000,2000.000,'2026-12-01 19:44:22'),(14,685.000,200.000,'2026-12-01 19:44:22');
/*!40000 ALTER TABLE `store_stock` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `suppliers`
--

DROP TABLE IF EXISTS `suppliers`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `suppliers` (
  `supplier_id` bigint NOT NULL AUTO_INCREMENT,
  `name` varchar(160) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `contact` varchar(120) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `phone` varchar(30) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `address` text CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci,
  `is_active` tinyint(1) NOT NULL DEFAULT '1',
  PRIMARY KEY (`supplier_id`),
  UNIQUE KEY `name` (`name`)
) ENGINE=InnoDB AUTO_INCREMENT=9 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `suppliers`
--

LOCK TABLES `suppliers` WRITE;
/*!40000 ALTER TABLE `suppliers` DISABLE KEYS */;
INSERT INTO `suppliers` VALUES (1,'Ashulia Knit Fabrics','Sales desk',NULL,'Ashulia, Savar, Dhaka',1),(2,'Gazipur Woven Mills','Sales desk',NULL,'Konabari, Gazipur',1),(3,'Tongi Trims & Accessories','Sales desk',NULL,'Tongi, Gazipur',1),(4,'Fatullah Packaging House','Sales desk',NULL,'Fatullah, Narayanganj',1);
/*!40000 ALTER TABLE `suppliers` ENABLE KEYS */;
UNLOCK TABLES;

--
-- Table structure for table `users`
--

DROP TABLE IF EXISTS `users`;
/*!40101 SET @saved_cs_client     = @@character_set_client */;
/*!50503 SET character_set_client = utf8mb4 */;
CREATE TABLE `users` (
  `user_id` bigint NOT NULL AUTO_INCREMENT,
  `role_id` int NOT NULL,
  `username` varchar(80) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `password_hash` varchar(255) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `full_name` varchar(120) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL,
  `email` varchar(160) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `phone` varchar(20) CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci DEFAULT NULL,
  `address` text CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci,
  `photo` mediumtext CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci,
  `is_active` tinyint(1) NOT NULL DEFAULT '1',
  `approval_status` enum('Approved','Waiting') CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci NOT NULL DEFAULT 'Approved',
  `created_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP,
  `updated_at` timestamp NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
  PRIMARY KEY (`user_id`),
  UNIQUE KEY `username` (`username`),
  UNIQUE KEY `email` (`email`),
  KEY `role_id` (`role_id`),
  CONSTRAINT `users_ibfk_1` FOREIGN KEY (`role_id`) REFERENCES `roles` (`role_id`)
) ENGINE=InnoDB AUTO_INCREMENT=126 DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;
/*!40101 SET character_set_client = @saved_cs_client */;

--
-- Dumping data for table `users`
--

LOCK TABLES `users` WRITE;
/*!40000 ALTER TABLE `users` DISABLE KEYS */;
INSERT INTO `users` VALUES (1,6,'admin','pbkdf2_sha256$100000$4d1a75abb32e218863eae58923e0643f$cbfd35c49bec6312635447f8690bddddef3c053e05700d614a21305ea23d5c50','System Admin','admin@example.com',NULL,NULL,NULL,1,'Approved','2026-11-21 09:01:10','2026-12-03 16:11:19'),(86,1,'Buyer_Niloy','pbkdf2_sha256$100000$2e9b31e4e9e940cf80c4f6410b410220$8becdbfa86f28a188cc4819e0f3491c77b0c87080a296f74f5eabe9b8e9d93aa','Buyer Niloy','user1@example.com','01700000000','House 1, Road 1, Dhaka, Bangladesh',NULL,1,'Approved','2026-11-26 15:44:03','2026-12-03 16:11:19'),(87,2,'Merchandiser_Ratul','pbkdf2_sha256$100000$b29346c63d96f277f2b6e69a145b639a$306a304a9b8aa9cd70c93a8a8dd04ba71a1de92a0d8de3415a9c99caabaadbe6','Merchandiser Ratul','user2@example.com','01700000000','House 1, Road 1, Dhaka, Bangladesh',NULL,1,'Approved','2026-11-26 15:45:31','2026-12-03 16:11:19'),(89,4,'Qc_Inspector','pbkdf2_sha256$100000$d14190ba35b2eb992464fffc7719f2db$ebd0b94d57e24e4fb51a33e756d8def476cdae3355beaf23b73d713e1de44c5e','QC Inspector Esha','user3@example.com','01700000000','House 1, Road 1, Dhaka, Bangladesh',NULL,1,'Approved','2026-11-26 16:05:41','2026-12-03 16:11:19'),(90,7,'Production_Manager','pbkdf2_sha256$100000$d68e723ae995045e9509bcae3e63974f$b269160b973bf06d18d69ca306fd093313723911ef21e8d350cff138bb2f2c06','Production Manager Hassan','user4@example.com','01700000000','House 1, Road 1, Dhaka, Bangladesh',NULL,1,'Approved','2026-11-26 16:09:55','2026-12-03 16:11:19'),(94,3,'Store_Officer','pbkdf2_sha256$100000$2f664fd132b8d24f5d118c2f686b521f$31df62f1fb4acd4bd07882e694996a2df0e88b4d4048d966ed608ebdc342ab99','Store Officer Sami','user5@example.com','01700000000','House 1, Road 1, Dhaka, Bangladesh',NULL,1,'Approved','2026-11-26 16:17:39','2026-12-03 16:11:19'),(107,5,'Customer_Imty','pbkdf2_sha256$100000$bdb56cac7fe60161320addf1c20175bb$e66c77be592a4be758a035d8c85214a2f6730b7f7eb85bb64cee670b37508505','Customer Imty','user6@example.com','01700000000','House 1, Road 1, Dhaka, Bangladesh',NULL,1,'Approved','2026-11-27 16:31:49','2026-12-03 16:11:19'),(123,4,'stafftrail','pbkdf2_sha256$100000$4dd5991ec63f546d9d87bbe3b20860e6$0f3798f80a5e1f638497bd5ad83a23c73377fcab12911a1cc741206b5c5320b5','Ratul Hassan Niloy','user7@example.com','01700000000','House 1, Road 1, Dhaka, Bangladesh',NULL,1,'Approved','2026-12-01 18:16:01','2026-12-03 16:11:19');
/*!40000 ALTER TABLE `users` ENABLE KEYS */;
UNLOCK TABLES;

-- v28: surplus-shop email opt-out (see the change history at the top)
ALTER TABLE `users` ADD COLUMN `shop_emails` tinyint(1) NOT NULL DEFAULT '1' AFTER `photo`;

--
-- Dumping events for database 'garmentoms_bd'
--

--
-- Dumping routines for database 'garmentoms_bd'
--
/*!40103 SET TIME_ZONE=@OLD_TIME_ZONE */;

/*!40101 SET SQL_MODE=@OLD_SQL_MODE */;
/*!40014 SET FOREIGN_KEY_CHECKS=@OLD_FOREIGN_KEY_CHECKS */;
/*!40014 SET UNIQUE_CHECKS=@OLD_UNIQUE_CHECKS */;
/*!40101 SET CHARACTER_SET_CLIENT=@OLD_CHARACTER_SET_CLIENT */;
/*!40101 SET CHARACTER_SET_RESULTS=@OLD_CHARACTER_SET_RESULTS */;
/*!40101 SET COLLATION_CONNECTION=@OLD_COLLATION_CONNECTION */;
/*!40111 SET SQL_NOTES=@OLD_SQL_NOTES */;

-- Dump completed on 2026-12-06 15:49:01
